/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of SerialPortManager - see LICENSE.md.
 */

/*!
 * \file Dissector.cpp
 * \brief Implementation of Dissector.h.
 */

#include "Dissector.h"
#include "ByteAnalysis.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>

namespace Dissector {

// =================================================================================================
// The parsed definition
// =================================================================================================

enum class Kind { Uint, Int, Float, Bytes, Text, Bcd };

struct Condition {
	enum class Op { Eq, Ne, Lt, Gt, Le, Ge, In } op = Op::Eq;
	std::string field;
	std::vector<double> values;
};

struct Bit { int low = 0, high = 0; std::string name; };

struct Node {
	int line = 0;
	bool isWhen = false;
	Condition when;
	std::vector<Node> children;
	// A field.
	std::string name;
	Kind kind = Kind::Uint;
	int size = 0;               /*!< numbers: bytes; bytes / text / bcd: fixed size (0 = see below) */
	std::string sizeField;      /*!< size from a field */
	bool rest = false, zero = false;
	bool orderGiven = false, little = false;
	double scale = 1, add = 0;
	std::string unit;
	bool hex = false, hidden = false;
	std::vector<std::pair<double, std::string>> enums;
	std::vector<Bit> bits;
};

struct Protocol {
	std::string name;
	std::vector<uint8_t> sync, end;
	size_t fixedLength = 0;
	std::string lengthField;
	double lengthMul = 1, lengthAdd = 0;
	bool little = false;
	// Checksum.
	bool checksum = false;
	std::string algorithm;
	int checksumBytes = 0;
	const Analysis::CrcSpec* crc = nullptr;
	const Analysis::SumSpec* sum = nullptr;
	long from = 0, to = 0, at = 0;
	bool checksumLittle = false;
	std::vector<Condition> matches;
	std::vector<Node> nodes;
	bool framed() const { return fixedLength || !lengthField.empty() || !end.empty(); }
};

namespace {
	// --- text helpers ----------------------------------------------------------------------------
	std::string lower(std::string s) {
		for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		return s;
	}

	// Splits a line into words: "quoted text" is one word (also inside: 0x81="Read reply"); # starts a comment.
	std::vector<std::string> words(const std::string& line) {
		std::vector<std::string> out;
		std::string cur;
		bool have = false;
		for (size_t i = 0; i < line.size(); ++i) {
			const char c = line[i];
			if (c == '"') {
				const size_t close = line.find('"', i + 1);
				cur += line.substr(i + 1, close == std::string::npos ? std::string::npos : close - i - 1);
				have = true;
				if (close == std::string::npos) break;
				i = close;
			}
			else if (c == '#') break;
			else if (std::isspace(static_cast<unsigned char>(c))) {
				if (have) out.push_back(cur);
				cur.clear();
				have = false;
			}
			else { cur += c; have = true; }
		}
		if (have) out.push_back(cur);
		return out;
	}

	bool number(const std::string& s, double& out) {
		if (s.empty()) return false;
		char* end = nullptr;
		const bool negative = s[0] == '-';
		const std::string body = negative || s[0] == '+' ? s.substr(1) : s;
		double v = 0;
		if (body.size() > 2 && body[0] == '0' && (body[1] == 'x' || body[1] == 'X')) {
			const unsigned long long u = std::strtoull(body.c_str() + 2, &end, 16);
			if (*end || end == body.c_str() + 2) return false;
			v = static_cast<double>(u);
		}
		else {
			v = std::strtod(body.c_str(), &end);
			if (*end || end == body.c_str()) return false;
		}
		out = negative ? -v : v;
		return true;
	}

	bool hexBytes(const std::vector<std::string>& w, size_t from, std::vector<uint8_t>& out) {
		std::string all;
		for (size_t i = from; i < w.size(); ++i) all += w[i];
		if (all.size() >= 2 && all[0] == '0' && (all[1] == 'x' || all[1] == 'X')) all = all.substr(2);
		if (all.empty() || all.size() % 2) return false;
		for (size_t i = 0; i < all.size(); i += 2) {
			char* end = nullptr;
			const std::string pair = all.substr(i, 2);
			const unsigned long v = std::strtoul(pair.c_str(), &end, 16);
			if (*end) return false;
			out.push_back(static_cast<uint8_t>(v));
		}
		return true;
	}

	std::string formatNumber(double v) {
		char buf[48];
		std::snprintf(buf, sizeof buf, "%.10g", v);
		return buf;
	}

	std::string hexText(const uint8_t* p, size_t n, size_t max = 16) {
		static constexpr char k[] = "0123456789ABCDEF";
		std::string s;
		for (size_t i = 0; i < n && i < max; ++i) { if (i) s += ' '; s += k[p[i] >> 4]; s += k[p[i] & 15]; }
		if (n > max) s += " ...";
		return s;
	}

	// --- parsing ---------------------------------------------------------------------------------
	struct Parser {
		explicit Parser(std::vector<ParseError>& e) : errors(e) {}
		std::vector<ParseError>& errors;
		Protocol* p = nullptr;
		std::vector<std::vector<Node>*> stack; // the node list being filled (when blocks nest)
		std::vector<std::string> known;        // field names so far
		std::vector<int> matchLines;           // where each "match" is (checked at the end of the protocol)
		bool bad = false;

		void error(int line, const std::string& m) { errors.push_back({ line, m }); bad = true; }

		bool condition(int line, const std::vector<std::string>& w, size_t i, Condition& c, bool laterField = false) {
			// A == v | A != v | A < v ... | A in v1,v2,...
			if (w.size() < i + 3) { error(line, "condition: field, operator and value expected (cmd == 1)"); return false; }
			c.field = w[i];
			if (!laterField && std::find(known.begin(), known.end(), c.field) == known.end()) { error(line, "unknown field \"" + c.field + "\" (it must come before)"); return false; }
			const std::string op = lower(w[i + 1]);
			using O = Condition::Op;
			if (op == "==" || op == "=") c.op = O::Eq;
			else if (op == "!=") c.op = O::Ne;
			else if (op == "<") c.op = O::Lt;
			else if (op == ">") c.op = O::Gt;
			else if (op == "<=") c.op = O::Le;
			else if (op == ">=") c.op = O::Ge;
			else if (op == "in") c.op = O::In;
			else { error(line, "unknown operator \"" + w[i + 1] + "\""); return false; }
			std::string rest;
			for (size_t k = i + 2; k < w.size(); ++k) rest += w[k];
			size_t start = 0;
			while (start <= rest.size()) {
				const size_t comma = rest.find(',', start);
				const std::string item = rest.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
				double v = 0;
				if (!number(item, v)) { error(line, "not a number: \"" + item + "\""); return false; }
				c.values.push_back(v);
				if (comma == std::string::npos) break;
				start = comma + 1;
			}
			if (c.values.empty()) { error(line, "value expected"); return false; }
			return true;
		}

		bool type(int line, const std::string& t, Node& n) {
			std::string s = lower(t);
			if (s.size() > 2 && (s.substr(s.size() - 2) == "le" || s.substr(s.size() - 2) == "be")) {
				n.orderGiven = true;
				n.little = s.substr(s.size() - 2) == "le";
				s = s.substr(0, s.size() - 2);
			}
			struct T { const char* name; Kind kind; int size; };
			static const T types[] = { { "u8", Kind::Uint, 1 }, { "i8", Kind::Int, 1 }, { "u16", Kind::Uint, 2 }, { "i16", Kind::Int, 2 },
				{ "u24", Kind::Uint, 3 }, { "i24", Kind::Int, 3 }, { "u32", Kind::Uint, 4 }, { "i32", Kind::Int, 4 }, { "u64", Kind::Uint, 8 },
				{ "i64", Kind::Int, 8 }, { "f32", Kind::Float, 4 }, { "f64", Kind::Float, 8 }, { "float", Kind::Float, 4 }, { "double", Kind::Float, 8 },
				{ "bytes", Kind::Bytes, 0 }, { "text", Kind::Text, 0 }, { "bcd", Kind::Bcd, 0 } };
			for (const T& x : types) if (s == x.name) { n.kind = x.kind; n.size = x.size; return true; }
			error(line, "unknown type \"" + t + "\"");
			return false;
		}

		void field(int line, const std::vector<std::string>& w) {
			if (w.size() < 3) { error(line, "field: name and type expected"); return; }
			Node n;
			n.line = line;
			n.name = w[1];
			if (!type(line, w[2], n)) return;
			size_t i = 3;
			if (n.kind == Kind::Bytes || n.kind == Kind::Text || n.kind == Kind::Bcd) {
				if (i >= w.size()) { error(line, "size expected after " + w[2] + " (a number, a field, * or zero)"); return; }
				double v = 0;
				const std::string sz = lower(w[i]);
				if (sz == "*") n.rest = true;
				else if (sz == "zero" && n.kind == Kind::Text) n.zero = true;
				else if (number(w[i], v) && v >= 0) n.size = static_cast<int>(v);
				else if (std::find(known.begin(), known.end(), w[i]) != known.end()) n.sizeField = w[i];
				else { error(line, "size \"" + w[i] + "\": not a number nor a field before"); return; }
				++i;
			}
			while (i < w.size()) {
				const std::string o = lower(w[i]);
				double v = 0;
				if (o == "scale" && i + 1 < w.size() && number(w[i + 1], v)) { n.scale = v; i += 2; }
				else if (o == "offset" && i + 1 < w.size() && number(w[i + 1], v)) { n.add = v; i += 2; }
				else if (o == "unit" && i + 1 < w.size()) { n.unit = w[i + 1]; i += 2; }
				else if (o == "hex") { n.hex = true; ++i; }
				else if (o == "hidden") { n.hidden = true; ++i; }
				else if (o == "little" || o == "big") { n.orderGiven = true; n.little = o == "little"; ++i; }
				else if (o == "enum" || o == "bits") {
					++i;
					while (i < w.size() && w[i].find('=') != std::string::npos) {
						const size_t eq = w[i].find('=');
						const std::string key = w[i].substr(0, eq), value = w[i].substr(eq + 1);
						if (o == "enum") {
							if (!number(key, v)) { error(line, "enum: not a number: \"" + key + "\""); return; }
							n.enums.emplace_back(v, value);
						}
						else {
							Bit b;
							const size_t dash = key.find('-');
							double lo = 0, hi = 0;
							if (!number(key.substr(0, dash), lo) || (dash != std::string::npos && !number(key.substr(dash + 1), hi))) {
								error(line, "bits: \"" + key + "\" is not a bit or a range (2-3)"); return;
							}
							b.low = static_cast<int>(lo);
							b.high = dash == std::string::npos ? b.low : static_cast<int>(hi);
							if (b.high < b.low) std::swap(b.low, b.high);
							b.name = value;
							n.bits.push_back(b);
						}
						++i;
					}
				}
				else { error(line, "unknown option \"" + w[i] + "\""); return; }
			}
			if ((!n.enums.empty() || !n.bits.empty()) && (n.kind == Kind::Bytes || n.kind == Kind::Text || n.kind == Kind::Float)) {
				error(line, "enum / bits need an integer type"); return;
			}
			known.push_back(n.name);
			stack.back()->push_back(std::move(n));
		}

		void protocolLine(int line, const std::vector<std::string>& w) {
			const std::string d = lower(w[0]);
			double v = 0;
			if (d == "sync") { if (!hexBytes(w, 1, p->sync)) error(line, "sync: hex bytes expected (AA 55)"); }
			else if (d == "end" && w.size() > 1) { if (!hexBytes(w, 1, p->end)) error(line, "end: hex bytes expected (0D 0A)"); }
			else if (d == "order") {
				if (w.size() == 2 && (lower(w[1]) == "little" || lower(w[1]) == "big")) p->little = lower(w[1]) == "little";
				else error(line, "order: little or big");
			}
			else if (d == "length") {
				if (w.size() == 2 && number(w[1], v) && v > 0) p->fixedLength = static_cast<size_t>(v);
				else if (w.size() >= 3 && lower(w[1]) == "field") {
					p->lengthField = w[2];
					// field len [* m] [+|- a]
					size_t i = 3;
					while (i + 1 < w.size()) {
						double x = 0;
						if (!number(w[i + 1], x)) { error(line, "length: number expected after " + w[i]); return; }
						if (w[i] == "*") p->lengthMul = x;
						else if (w[i] == "+") p->lengthAdd += x;
						else if (w[i] == "-") p->lengthAdd -= x;
						else { error(line, "length: * + or - expected"); return; }
						i += 2;
					}
					if (i != w.size()) error(line, "length: something missing at the end");
				}
				else error(line, "length: a number of bytes, or field NAME [* N] [+ N]");
			}
			else if (d == "checksum") {
				if (w.size() < 2) { error(line, "checksum: the algorithm expected (CRC-16/MODBUS, XOR...)"); return; }
				p->checksum = true;
				p->algorithm = w[1];
				const std::string want = lower(w[1]);
				for (const Analysis::CrcSpec& c : Analysis::crcCatalogue()) if (lower(c.name) == want) p->crc = &c;
				if (!p->crc) for (const Analysis::SumSpec& s : Analysis::sumCatalogue()) if (lower(s.name) == want) p->sum = &s;
				if (!p->crc && !p->sum) { error(line, "unknown checksum \"" + w[1] + "\" (the names of the Byte Analyzer)"); return; }
				p->algorithm = p->crc ? p->crc->name : p->sum->name;
				p->checksumBytes = ((p->crc ? p->crc->width : p->sum->width) + 7) / 8;
				p->from = 0;
				p->to = -p->checksumBytes - 1;
				p->at = -p->checksumBytes;
				for (size_t i = 2; i < w.size(); ++i) {
					const std::string o = lower(w[i]);
					if ((o == "from" || o == "to" || o == "at") && i + 1 < w.size() && number(w[i + 1], v)) {
						(o == "from" ? p->from : o == "to" ? p->to : p->at) = static_cast<long>(v);
						++i;
					}
					else if (o == "little" || o == "big") p->checksumLittle = o == "little";
					else { error(line, "checksum: from N, to N, at N, little or big expected"); return; }
				}
			}
			else if (d == "match") {
				Condition c;
				if (condition(line, w, 1, c, true)) { p->matches.push_back(c); matchLines.push_back(line); }
			}
			else if (d == "field") field(line, w);
			else if (d == "when") {
				Node n;
				n.line = line;
				n.isWhen = true;
				condition(line, w, 1, n.when); // a wrong condition still opens the block (its "end" follows)
				stack.back()->push_back(std::move(n));
				stack.push_back(&stack.back()->back().children);
			}
			else error(line, "unknown word \"" + w[0] + "\"");
		}
	};

	// --- decoding --------------------------------------------------------------------------------
	bool holds(const Condition& c, const std::map<std::string, double>& values) {
		const auto it = values.find(c.field);
		if (it == values.end()) return false;
		const double v = it->second;
		using O = Condition::Op;
		switch (c.op) {
		case O::Eq: return v == c.values[0];
		case O::Ne: return v != c.values[0];
		case O::Lt: return v < c.values[0];
		case O::Gt: return v > c.values[0];
		case O::Le: return v <= c.values[0];
		case O::Ge: return v >= c.values[0];
		case O::In: return std::find(c.values.begin(), c.values.end(), v) != c.values.end();
		}
		return false;
	}

	// The bytes of the fixed-size fields after index i (what "bytes *" leaves for them).
	size_t trailing(const std::vector<Node>& nodes, size_t i) {
		size_t sum = 0;
		for (size_t k = i + 1; k < nodes.size(); ++k) {
			const Node& n = nodes[k];
			if (n.isWhen || n.rest || n.zero || !n.sizeField.empty()) continue;
			sum += static_cast<size_t>(n.size);
		}
		return sum;
	}

	struct Context {
		Context(const Protocol& protocol, const uint8_t* data, size_t size) : p(protocol), d(data), n(size) {}
		const Protocol& p;
		const uint8_t* d;
		size_t n;
		size_t pos = 0;
		std::map<std::string, double> values;
		std::vector<Field> out;
		std::string error;
	};

	bool decodeNodes(const std::vector<Node>& nodes, int depth, Context& c) {
		for (size_t idx = 0; idx < nodes.size(); ++idx) {
			const Node& n = nodes[idx];
			if (n.isWhen) {
				if (holds(n.when, c.values) && !decodeNodes(n.children, depth + 1, c)) return false;
				continue;
			}
			size_t size = static_cast<size_t>(n.size);
			const bool sized = n.kind == Kind::Bytes || n.kind == Kind::Text || n.kind == Kind::Bcd;
			bool zeroEnd = false;
			if (sized) {
				if (n.rest) {
					const size_t keep = trailing(nodes, idx);
					size = c.n > c.pos + keep ? c.n - c.pos - keep : 0;
				}
				else if (n.zero) {
					size_t k = c.pos;
					while (k < c.n && c.d[k] != 0) ++k;
					zeroEnd = k < c.n;
					size = k - c.pos + (zeroEnd ? 1 : 0);
				}
				else if (!n.sizeField.empty()) {
					const auto it = c.values.find(n.sizeField);
					const double v = it == c.values.end() ? 0 : it->second;
					size = v > 0 ? static_cast<size_t>(v) : 0;
				}
			}
			if (c.pos + size > c.n) {
				c.error = "too short for " + n.name + " (" + std::to_string(size) + " bytes at " + std::to_string(c.pos) + ")";
				return false;
			}
			Field f;
			f.name = n.name;
			f.offset = c.pos;
			f.size = size;
			f.depth = depth;
			f.hidden = n.hidden;
			const uint8_t* p = c.d + c.pos;
			if (n.kind == Kind::Bytes) f.value = size ? hexText(p, size) : "(none)";
			else if (n.kind == Kind::Text) {
				std::string t;
				for (size_t k = 0; k < size - (zeroEnd ? 1 : 0); ++k) {
					const uint8_t b = p[k];
					if (b >= 32 && b < 127) t += static_cast<char>(b);
					else { char e[8]; std::snprintf(e, sizeof e, "\\x%02X", b); t += e; }
				}
				f.value = "\"" + t + "\"";
			}
			else if (n.kind == Kind::Bcd) {
				std::string t;
				double v = 0;
				bool ok = true;
				for (size_t k = 0; k < size; ++k) {
					const int hi = p[k] >> 4, lo = p[k] & 15;
					if (hi > 9 || lo > 9) ok = false;
					t += static_cast<char>('0' + std::min(hi, 9));
					t += static_cast<char>('0' + std::min(lo, 9));
					v = v * 100 + hi * 10 + lo;
				}
				if (ok) {
					c.values[n.name] = v;
					f.number = v * n.scale + n.add;
					f.value = n.scale != 1 || n.add != 0 ? formatNumber(*f.number) : t;
				}
				else f.value = hexText(p, size) + " (not BCD)";
			}
			else {
				const bool little = n.orderGiven ? n.little : c.p.little;
				uint64_t u = 0;
				for (size_t k = 0; k < size; ++k) u = (u << 8) | p[little ? size - 1 - k : k];
				double raw = 0;
				if (n.kind == Kind::Uint) raw = static_cast<double>(u);
				else if (n.kind == Kind::Int) {
					const int bits = static_cast<int>(size) * 8;
					int64_t s = bits == 64 ? static_cast<int64_t>(u) : static_cast<int64_t>(u << (64 - bits)) >> (64 - bits);
					raw = static_cast<double>(s);
				}
				else if (size == 4) { uint32_t b = static_cast<uint32_t>(u); float x; std::memcpy(&x, &b, 4); raw = x; }
				else { double x; std::memcpy(&x, &u, 8); raw = x; }
				c.values[n.name] = raw;
				const double value = raw * n.scale + n.add;
				f.number = value;
				f.label = n.hex || !n.enums.empty() || !n.bits.empty();
				std::string text;
				if (n.hex && n.kind != Kind::Float) {
					char b[32];
					std::snprintf(b, sizeof b, "0x%0*llX", static_cast<int>(size * 2), static_cast<unsigned long long>(u));
					text = b;
				}
				else text = formatNumber(value);
				if (!n.unit.empty()) text += " " + n.unit;
				for (const auto& [key, name] : n.enums)
					if (key == raw) { text = name + " (" + text + ")"; break; }
				if (!n.bits.empty()) {
					std::string flags;
					for (const Bit& b : n.bits) {
						const int width = b.high - b.low + 1;
						const uint64_t mask = width >= 64 ? ~0ull : ((1ull << width) - 1);
						const uint64_t v = (u >> b.low) & mask;
						if (width == 1) { if (v) flags += (flags.empty() ? "" : ",") + b.name; }
						else flags += (flags.empty() ? "" : ",") + b.name + "=" + std::to_string(v);
					}
					text += " [" + flags + "]";
				}
				f.value = text;
			}
			c.out.push_back(std::move(f));
			c.pos += size;
		}
		return true;
	}

	enum class Try { Frame, NoMatch, Incomplete };

	// The frame of protocol p at b[s..n): its length, then fields, checksum and match conditions.
	Try tryAt(const Protocol& p, const uint8_t* b, size_t n, size_t s, bool stream, bool strict, Frame& frame) {
		const size_t avail = n - s;
		if (!p.sync.empty()) {
			const size_t k = std::min(avail, p.sync.size());
			if (!std::equal(p.sync.begin(), p.sync.begin() + static_cast<std::ptrdiff_t>(k), b + s)) return Try::NoMatch;
			if (k < p.sync.size()) return stream ? Try::Incomplete : Try::NoMatch;
		}
		size_t len = 0;
		if (p.fixedLength) len = p.fixedLength;
		else if (!p.lengthField.empty()) {
			Context c{ p, b + s, avail };
			decodeNodes(p.nodes, 0, c);
			const auto it = c.values.find(p.lengthField);
			if (it == c.values.end()) return stream ? Try::Incomplete : Try::NoMatch;
			const double l = it->second * p.lengthMul + p.lengthAdd;
			if (l <= 0 || l > 65536) return Try::NoMatch;
			len = static_cast<size_t>(l);
		}
		else if (!p.end.empty()) {
			const auto from = b + s + p.sync.size();
			const auto it = std::search(from, b + n, p.end.begin(), p.end.end());
			if (it == b + n) return stream ? Try::Incomplete : Try::NoMatch;
			len = static_cast<size_t>(it - (b + s)) + p.end.size();
		}
		else if (!p.sync.empty()) {
			// Up to the next sync (or the end of the message).
			const auto it = std::search(b + s + p.sync.size(), b + n, p.sync.begin(), p.sync.end());
			if (it == b + n && stream) return Try::Incomplete;
			len = static_cast<size_t>(it - (b + s));
		}
		else len = avail;
		if (len > avail) return stream ? Try::Incomplete : Try::NoMatch;
		if (len == 0) return Try::NoMatch;

		const uint8_t* d = b + s;
		frame = Frame();
		frame.protocol = p.name;
		frame.offset = s;
		frame.size = len;
		// The field area: without the end bytes.
		const size_t body = !p.end.empty() && len >= p.end.size() + p.sync.size() && p.fixedLength == 0 && p.lengthField.empty() ? len - p.end.size() : len;
		Context c{ p, d, body };
		if (!decodeNodes(p.nodes, 0, c)) frame.error = c.error;
		frame.fields = std::move(c.out);
		for (const Condition& m : p.matches) if (!holds(m, c.values)) return Try::NoMatch;
		if (p.checksum) {
			auto place = [len](long v) { return v < 0 ? static_cast<long>(len) + v : v; };
			const long from = place(p.from), to = place(p.to), at = place(p.at);
			frame.hasChecksum = true;
			if (from < 0 || to < from || to >= static_cast<long>(len) || at < 0 || at + p.checksumBytes > static_cast<long>(len)) {
				frame.checksumText = p.algorithm + ": frame too short";
				if (strict) return Try::NoMatch;
			}
			else {
				const uint64_t want = p.crc ? Analysis::crc(*p.crc, d + from, static_cast<size_t>(to - from + 1)) : p.sum->compute(d + from, static_cast<size_t>(to - from + 1));
				uint64_t got = 0;
				for (int k = 0; k < p.checksumBytes; ++k) got = (got << 8) | d[at + (p.checksumLittle ? p.checksumBytes - 1 - k : k)];
				const int bits = p.crc ? p.crc->width : p.sum->width;
				const uint64_t mask = bits >= 64 ? ~0ull : ((1ull << bits) - 1);
				frame.checksumOk = (want & mask) == (got & mask);
				char buf[96];
				if (frame.checksumOk) std::snprintf(buf, sizeof buf, " 0x%0*llX ok", p.checksumBytes * 2, static_cast<unsigned long long>(got));
				else std::snprintf(buf, sizeof buf, " 0x%0*llX WRONG, expected 0x%0*llX", p.checksumBytes * 2, static_cast<unsigned long long>(got),
					p.checksumBytes * 2, static_cast<unsigned long long>(want & mask));
				frame.checksumText = p.algorithm + buf;
				if (strict && !frame.checksumOk) return Try::NoMatch;
			}
		}
		return Try::Frame;
	}
}

std::string Frame::summary(size_t maxFields) const {
	std::string s = protocol + ":";
	size_t shown = 0;
	for (const Field& f : fields) {
		if (f.hidden || f.value == "(none)") continue; // an empty "bytes *" says nothing
		if (shown++ == maxFields) { s += " ..."; break; }
		s += " " + f.name + "=" + f.value;
	}
	if (hasChecksum) s += checksumOk ? " [" + checksumText + "]" : " [" + checksumText + "]";
	if (!error.empty()) s += " - " + error;
	return s;
}

// =================================================================================================
// Definitions
// =================================================================================================

Definitions::Definitions() = default;
Definitions::~Definitions() = default;
Definitions::Definitions(Definitions&&) noexcept = default;
Definitions& Definitions::operator=(Definitions&&) noexcept = default;
Definitions::Definitions(const Definitions&) = default;
Definitions& Definitions::operator=(const Definitions&) = default;

bool Definitions::parse(const std::string& text) {
	protocols_.clear();
	errors_.clear();
	stream_.clear();
	Parser parser{ errors_ };
	std::unique_ptr<Protocol> current;
	int startLine = 0;
	auto finish = [&](int line) {
		if (!current) return;
		if (parser.stack.size() > 1) parser.error(line, "\"when\" without \"end\"");
		if (current->nodes.empty() && !parser.bad) parser.error(startLine, "protocol \"" + current->name + "\" has no fields");
		for (size_t i = 0; i < current->matches.size(); ++i)
			if (std::find(parser.known.begin(), parser.known.end(), current->matches[i].field) == parser.known.end())
				parser.error(parser.matchLines[i], "match: unknown field \"" + current->matches[i].field + "\"");
		if (!current->lengthField.empty() && std::find(parser.known.begin(), parser.known.end(), current->lengthField) == parser.known.end())
			parser.error(startLine, "length: unknown field \"" + current->lengthField + "\"");
		if (!parser.bad) protocols_.push_back(std::shared_ptr<const Protocol>(current.release()));
		current.reset();
		parser.stack.clear();
		parser.known.clear();
		parser.matchLines.clear();
	};
	int lineNo = 0;
	size_t start = 0;
	while (start <= text.size()) {
		const size_t nl = text.find('\n', start);
		std::string line = text.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
		++lineNo;
		start = nl == std::string::npos ? text.size() + 1 : nl + 1;
		const std::vector<std::string> w = words(line);
		if (w.empty()) continue;
		const std::string d = lower(w[0]);
		if (d == "protocol") {
			if (current) finish(lineNo);
			parser.bad = false;
			current = std::make_unique<Protocol>();
			current->name = w.size() > 1 ? w[1] : "Protocol";
			for (size_t i = 2; i < w.size(); ++i) current->name += " " + w[i];
			parser.p = current.get();
			parser.stack = { &current->nodes };
			startLine = lineNo;
			continue;
		}
		if (!current) { parser.error(lineNo, "\"protocol NAME\" expected first"); parser.bad = false; continue; }
		if (d == "end" && w.size() == 1) {
			if (parser.stack.size() > 1) parser.stack.pop_back();
			else finish(lineNo);
			continue;
		}
		parser.protocolLine(lineNo, w);
	}
	if (current) finish(lineNo);
	return errors_.empty();
}

std::vector<std::string> Definitions::names() const {
	std::vector<std::string> out;
	for (const auto& p : protocols_) out.push_back(p->name);
	return out;
}

std::vector<Frame> Definitions::decode(const std::vector<uint8_t>& message, const std::string& only) const {
	std::vector<Frame> out;
	const uint8_t* b = message.data();
	const size_t n = message.size();
	size_t pos = 0;
	bool boundary = true; // at the start, or right after a frame: protocols without sync may start here
	while (pos < n) {
		bool found = false;
		for (int pass = 0; pass < 2 && !found; ++pass) { // first with good checksums, then with wrong ones
			for (const auto& p : protocols_) {
				if (!only.empty() && p->name != only) continue;
				if (p->sync.empty() && !boundary) continue;
				Frame f;
				if (tryAt(*p, b, n, pos, false, pass == 0, f) == Try::Frame) {
					pos += f.size;
					out.push_back(std::move(f));
					found = true;
					break;
				}
			}
		}
		boundary = found;
		if (!found) ++pos;
	}
	return out;
}

std::vector<Frame> Definitions::feed(const uint8_t* data, size_t size, const std::string& only) {
	std::vector<const Protocol*> framed;
	for (const auto& p : protocols_)
		if ((only.empty() || p->name == only) && (!p->sync.empty() || p->framed())) framed.push_back(p.get());
	if (framed.empty()) return decode(std::vector<uint8_t>(data, data + size), only); // nothing to cut a stream with
	stream_.insert(stream_.end(), data, data + size);
	std::vector<Frame> out;
	size_t pos = 0;
	bool boundary = true;
	while (pos < stream_.size()) {
		const uint8_t* b = stream_.data();
		const size_t n = stream_.size();
		bool found = false, wait = false;
		for (int pass = 0; pass < 2 && !found && !wait; ++pass) {
			for (const Protocol* p : framed) {
				if (p->sync.empty() && !boundary) continue;
				Frame f;
				const Try t = tryAt(*p, b, n, pos, true, pass == 0, f);
				if (t == Try::Frame) {
					pos += f.size;
					f.offset = 0;
					out.push_back(std::move(f));
					found = true;
					break;
				}
				if (t == Try::Incomplete) { wait = true; break; }
			}
		}
		if (wait) break;
		boundary = found;
		if (!found) ++pos;
	}
	stream_.erase(stream_.begin(), stream_.begin() + static_cast<std::ptrdiff_t>(std::min(pos, stream_.size())));
	if (stream_.size() > 65536) stream_.erase(stream_.begin(), stream_.end() - 65536);
	return out;
}

const char* example() {
	return R"(# Protocol definitions: one or more "protocol ... end" blocks.
# The frames each port receives (and sends) are decoded with them.

protocol "Sensor"
  sync AA 55                      # every frame starts with AA 55
  length field len + 6            # whole frame: len + 6 bytes
  checksum CRC-16/MODBUS from 0 to -3 at -2 little
  field start   bytes 2 hidden
  field cmd     u8  enum 1=Read 2=Write 0x81="Read reply" 0x82="Write reply"
  field len     u8 hidden
  when cmd == 0x81
    field temp  i16le scale 0.1 unit "°C"
    field hum   u8 unit %
    field flags u8 bits 0=ready 1=error 2-3=mode
  end
  when cmd == 2
    field value u16le
  end
  field data    bytes *
  field crc     u16le hex hidden
end

protocol "Text command"
  end 0D 0A                       # a line of text
  field text    text *
end
)";
}

}
