/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of LedgerVault (private source; the program's license: LICENSE.md).
 */

#pragma once

#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <vector>

/*!
 * \file Json.h
 * \brief A little JSON: a writer that builds text and a reader. Used by the Android bridge (LedgerVaultJni.cpp: what the
 * app sends and receives) and by the engine for the replies of the explorers and price providers (Online.h): the reader
 * never throws, stops a hostile nesting, says whether the text was well formed (parse(text, out)) and keeps each number
 * as written (Value::text(): amounts beyond the precision of double). UTF-8 throughout.
 */
namespace Json {

	/*! \brief s as a JSON string literal (quotes included). */
	inline std::string quote(const std::string& s) {
		std::string o = "\"";
		for (const unsigned char c : s) {
			switch (c) {
			case '"': o += "\\\""; break;
			case '\\': o += "\\\\"; break;
			case '\n': o += "\\n"; break;
			case '\r': o += "\\r"; break;
			case '\t': o += "\\t"; break;
			default:
				if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; }
				else o += static_cast<char>(c);
			}
		}
		return o + "\"";
	}

	/*! \brief Builds an object or an array: Writer w; w.key("a").str("x"); ... w.text(). */
	class Writer {
	public:
		Writer& beginObject() { sep(); out_ += '{'; first_.push_back(true); return *this; }
		Writer& endObject() { out_ += '}'; first_.pop_back(); return *this; }
		Writer& beginArray() { sep(); out_ += '['; first_.push_back(true); return *this; }
		Writer& endArray() { out_ += ']'; first_.pop_back(); return *this; }
		Writer& key(const std::string& k) { sep(); out_ += quote(k) + ":"; afterKey_ = true; return *this; }
		Writer& str(const std::string& v) { sep(); out_ += quote(v); return *this; }
		Writer& num(int64_t v) { sep(); out_ += std::to_string(v); return *this; }
		Writer& real(double v) { sep(); char b[40]; std::snprintf(b, sizeof b, "%.17g", v); out_ += b; return *this; }
		Writer& boolean(bool v) { sep(); out_ += v ? "true" : "false"; return *this; }
		Writer& null() { sep(); out_ += "null"; return *this; }
		Writer& raw(const std::string& json) { sep(); out_ += json; return *this; }
		const std::string& text() const { return out_; }

	private:
		void sep() {
			if (afterKey_) { afterKey_ = false; return; }
			if (!first_.empty()) {
				if (!first_.back()) out_ += ',';
				first_.back() = false;
			}
		}
		std::string out_;
		std::vector<bool> first_;
		bool afterKey_ = false;
	};

	/*! \brief A value read. */
	struct Value {
		enum class Type { Null, Bool, Number, String, Array, Object } type = Type::Null;
		bool b = false;
		double n = 0;
		std::string s;          /*!< a string; a number: its text as written (amounts beyond double: "5773252986299759339") */
		std::vector<Value> a;
		std::map<std::string, Value> o;

		const Value& operator[](const std::string& k) const {
			static const Value none;
			const auto it = o.find(k);
			return it == o.end() ? none : it->second;
		}
		bool has(const std::string& k) const { return o.count(k) > 0; }
		std::string str(const std::string& fallback = {}) const { return type == Type::String ? s : type == Type::Number ? std::to_string(static_cast<int64_t>(n)) : fallback; }
		int64_t integer(int64_t fallback = 0) const { return type == Type::Number ? static_cast<int64_t>(n) : type == Type::Bool ? (b ? 1 : 0) : fallback; }
		bool boolean(bool fallback = false) const { return type == Type::Bool ? b : type == Type::Number ? n != 0 : fallback; }
		/*! \brief A string or a number as written (no rounding through double); fallback otherwise. */
		std::string text(const std::string& fallback = {}) const { return type == Type::String || type == Type::Number ? s : fallback; }
		bool isNull() const { return type == Type::Null; }
		bool isArray() const { return type == Type::Array; }
		bool isObject() const { return type == Type::Object; }
	};

	/*! \brief Reads text; a malformed text gives what was read so far (never throws). */
	class Reader {
	public:
		explicit Reader(const std::string& text) : t_(text) {}
		Value parse() { Value v = value(); return v; }
		/*! \brief true if the whole text was one well-formed value (checked after parse()). */
		bool complete() { ws(); return !bad_ && i_ == t_.size(); }

	private:
		void ws() { while (i_ < t_.size() && (t_[i_] == ' ' || t_[i_] == '\n' || t_[i_] == '\r' || t_[i_] == '\t')) ++i_; }
		Value value() {
			ws();
			Value v;
			if (i_ >= t_.size()) { bad_ = true; return v; }
			if (++depth_ > 256) { bad_ = true; i_ = t_.size(); --depth_; return v; }  // a hostile nesting stops here
			struct Leave { int& d; ~Leave() { --d; } } leave{ depth_ };
			const char c = t_[i_];
			if (c == '{') {
				v.type = Value::Type::Object;
				++i_;
				ws();
				if (i_ < t_.size() && t_[i_] == '}') { ++i_; return v; }
				while (i_ < t_.size()) {
					ws();
					const std::string k = string();
					ws();
					if (i_ < t_.size() && t_[i_] == ':') ++i_;
					v.o[k] = value();
					ws();
					if (i_ < t_.size() && t_[i_] == ',') { ++i_; continue; }
					if (i_ < t_.size() && t_[i_] == '}') ++i_;
					break;
				}
			}
			else if (c == '[') {
				v.type = Value::Type::Array;
				++i_;
				ws();
				if (i_ < t_.size() && t_[i_] == ']') { ++i_; return v; }
				while (i_ < t_.size()) {
					v.a.push_back(value());
					ws();
					if (i_ < t_.size() && t_[i_] == ',') { ++i_; continue; }
					if (i_ < t_.size() && t_[i_] == ']') ++i_;
					break;
				}
			}
			else if (c == '"') { v.type = Value::Type::String; v.s = string(); }
			else if (t_.compare(i_, 4, "true") == 0) { v.type = Value::Type::Bool; v.b = true; i_ += 4; }
			else if (t_.compare(i_, 5, "false") == 0) { v.type = Value::Type::Bool; i_ += 5; }
			else if (t_.compare(i_, 4, "null") == 0) { i_ += 4; }
			else {
				const size_t start = i_;
				while (i_ < t_.size() && (std::isdigit(static_cast<unsigned char>(t_[i_])) || t_[i_] == '-' || t_[i_] == '+' || t_[i_] == '.' || t_[i_] == 'e' || t_[i_] == 'E')) ++i_;
				if (i_ == start) { bad_ = true; i_ = t_.size(); return v; }
				v.type = Value::Type::Number;
				v.s = t_.substr(start, i_ - start);
				v.n = std::strtod(v.s.c_str(), nullptr);
			}
			return v;
		}
		void utf8(std::string& o, uint32_t cp) {
			if (cp < 0x80) o += static_cast<char>(cp);
			else if (cp < 0x800) { o += static_cast<char>(0xC0 | (cp >> 6)); o += static_cast<char>(0x80 | (cp & 0x3F)); }
			else if (cp < 0x10000) { o += static_cast<char>(0xE0 | (cp >> 12)); o += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); o += static_cast<char>(0x80 | (cp & 0x3F)); }
			else { o += static_cast<char>(0xF0 | (cp >> 18)); o += static_cast<char>(0x80 | ((cp >> 12) & 0x3F)); o += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); o += static_cast<char>(0x80 | (cp & 0x3F)); }
		}
		std::string string() {
			std::string o;
			if (i_ >= t_.size() || t_[i_] != '"') { bad_ = true; return o; }
			++i_;
			while (i_ < t_.size() && t_[i_] != '"') {
				char c = t_[i_++];
				if (c != '\\' || i_ >= t_.size()) { o += c; continue; }
				c = t_[i_++];
				switch (c) {
				case 'n': o += '\n'; break;
				case 'r': o += '\r'; break;
				case 't': o += '\t'; break;
				case 'b': o += '\b'; break;
				case 'f': o += '\f'; break;
				case 'u': {
					uint32_t cp = static_cast<uint32_t>(std::strtoul(t_.substr(i_, 4).c_str(), nullptr, 16));
					i_ += 4;
					if (cp >= 0xD800 && cp <= 0xDBFF && t_.compare(i_, 2, "\\u") == 0) { // a surrogate pair
						const uint32_t low = static_cast<uint32_t>(std::strtoul(t_.substr(i_ + 2, 4).c_str(), nullptr, 16));
						if (low >= 0xDC00 && low <= 0xDFFF) { cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00); i_ += 6; }
					}
					utf8(o, cp);
					break;
				}
				default: o += c; break;
				}
			}
			if (i_ >= t_.size()) bad_ = true;
			++i_;
			return o;
		}
		const std::string& t_;
		size_t i_ = 0;
		int depth_ = 0;
		bool bad_ = false;
	};

	inline Value parse(const std::string& text) { return Reader(text).parse(); }
	/*! \brief Reads text into out; false if it is not one well-formed JSON value (out then holds what was read). */
	inline bool parse(const std::string& text, Value& out) {
		Reader r(text);
		out = r.parse();
		return r.complete();
	}
}
