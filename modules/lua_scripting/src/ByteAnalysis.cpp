/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of SerialPortManager - see LICENSE.md.
 */

/*!
 * \file ByteAnalysis.cpp
 * \brief Implementation of ByteAnalysis.h.
 */

#include "ByteAnalysis.h"
#include "HexUtils.h"

#include <algorithm>
#include <bit>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <limits>

namespace Analysis {

// ------------------------------------------------------------------------------------------------
// Checksums and CRCs
// ------------------------------------------------------------------------------------------------

namespace {
	uint64_t widthMask(int width) { return Utils::Bits::mask<uint64_t>(static_cast<unsigned>(width)); }

	uint64_t reflect(uint64_t value, int width) {
		uint64_t out = 0;
		for (int i = 0; i < width; ++i, value >>= 1) out = (out << 1) | (value & 1);
		return out;
	}

	uint64_t xorSum(const uint8_t* d, size_t n) { return Utils::Checksum::xor8(d, n); }
	uint64_t sum8(const uint8_t* d, size_t n) { return Utils::Checksum::sum8(d, n); }
	uint64_t sum8Twos(const uint8_t* d, size_t n) { return Utils::Checksum::twosComplement8(d, n); }
	uint64_t sum8Ones(const uint8_t* d, size_t n) { return static_cast<uint8_t>(~Utils::Checksum::sum8(d, n)); }
	uint64_t sum16(const uint8_t* d, size_t n) { return Utils::Checksum::sum16(d, n); }
	uint64_t sum32(const uint8_t* d, size_t n) {
		uint32_t s = 0;
		for (size_t i = 0; i < n; ++i) s += d[i];
		return s;
	}
	// LIN classic checksum: 8-bit sum with end-around carry, inverted.
	uint64_t sumCarryInv(const uint8_t* d, size_t n) {
		unsigned s = 0;
		for (size_t i = 0; i < n; ++i) {
			s += d[i];
			if (s > 0xFF) s -= 0xFF;
		}
		return static_cast<uint8_t>(~s);
	}
	uint64_t fletcher16(const uint8_t* d, size_t n) {
		uint32_t a = 0, b = 0;
		for (size_t i = 0; i < n; ++i) {
			a = (a + d[i]) % 255;
			b = (b + a) % 255;
		}
		return (b << 8) | a;
	}
	uint64_t adler32(const uint8_t* d, size_t n) {
		uint32_t a = 1, b = 0;
		for (size_t i = 0; i < n; ++i) {
			a = (a + d[i]) % 65521;
			b = (b + a) % 65521;
		}
		return (static_cast<uint64_t>(b) << 16) | a;
	}
	// RFC 1071: ones' complement of the ones' complement sum of 16-bit big-endian words.
	uint64_t internet16(const uint8_t* d, size_t n) {
		uint32_t s = 0;
		for (size_t i = 0; i + 1 < n; i += 2) s += (static_cast<uint32_t>(d[i]) << 8) | d[i + 1];
		if (n % 2) s += static_cast<uint32_t>(d[n - 1]) << 8;
		while (s >> 16) s = (s & 0xFFFF) + (s >> 16);
		return static_cast<uint16_t>(~s);
	}
}

uint64_t crc(const CrcSpec& spec, const uint8_t* data, size_t size) {
	const int width = std::clamp(spec.width, 1, 64);
	const uint64_t mask = widthMask(width);
	const uint64_t top = uint64_t{ 1 } << (width - 1);
	uint64_t reg = spec.init & mask;
	for (size_t i = 0; i < size; ++i) {
		const uint8_t byte = spec.refIn ? Utils::Bits::reverse(data[i]) : data[i];
		for (int b = 7; b >= 0; --b) {
			const bool in = ((byte >> b) & 1) != 0;
			const bool msb = (reg & top) != 0;
			reg = (reg << 1) & mask;
			if (in != msb) reg ^= spec.poly & mask;
		}
	}
	if (spec.refOut) reg = reflect(reg, width);
	return (reg ^ spec.xorOut) & mask;
}

const std::vector<CrcSpec>& crcCatalogue() {
	static const std::vector<CrcSpec> list = {
		{ "CRC-8/SMBUS", 8, 0x07, 0x00, false, false, 0x00, 0xF4, "SMBus PEC, ATM HEC" },
		{ "CRC-8/MAXIM-DOW", 8, 0x31, 0x00, true, true, 0x00, 0xA1, "Dallas/Maxim 1-Wire ROM codes, DS18B20" },
		{ "CRC-8/AUTOSAR", 8, 0x2F, 0xFF, false, false, 0xFF, 0xDF, "AUTOSAR E2E" },
		{ "CRC-8/SAE-J1850", 8, 0x1D, 0xFF, false, false, 0xFF, 0x4B, "SAE J1850, automotive" },
		{ "CRC-8/ROHC", 8, 0x07, 0xFF, true, true, 0x00, 0xD0, "Robust Header Compression" },
		{ "CRC-8/CDMA2000", 8, 0x9B, 0xFF, false, false, 0x00, 0xDA, "CDMA2000" },
		{ "CRC-8/DVB-S2", 8, 0xD5, 0x00, false, false, 0x00, 0xBC, "DVB-S2" },
		{ "CRC-8/BLUETOOTH", 8, 0xA7, 0x00, true, true, 0x00, 0x26, "Bluetooth header error check" },
		{ "CRC-8/I-432-1", 8, 0x07, 0x00, false, false, 0x55, 0xA1, "ITU-T I.432.1 (ATM)" },
		{ "CRC-8/NRSC-5", 8, 0x31, 0xFF, false, false, 0x00, 0xF7, "Sensirion sensors (SHT3x, SGP)" },
		{ "CRC-15/CAN", 15, 0x4599, 0x0000, false, false, 0x0000, 0x059E, "CAN 2.0 frames" },
		{ "CRC-16/MODBUS", 16, 0x8005, 0xFFFF, true, true, 0x0000, 0x4B37, "Modbus RTU (sent low byte first)" },
		{ "CRC-16/ARC", 16, 0x8005, 0x0000, true, true, 0x0000, 0xBB3D, "\"CRC-16\", IBM, LHA" },
		{ "CRC-16/IBM-3740", 16, 0x1021, 0xFFFF, false, false, 0x0000, 0x29B1, "\"CCITT-FALSE\", many devices" },
		{ "CRC-16/XMODEM", 16, 0x1021, 0x0000, false, false, 0x0000, 0x31C3, "XMODEM, ZMODEM, \"CCITT\" (zero init)" },
		{ "CRC-16/KERMIT", 16, 0x1021, 0x0000, true, true, 0x0000, 0x2189, "Kermit, \"CCITT true\"" },
		{ "CRC-16/IBM-SDLC", 16, 0x1021, 0xFFFF, true, true, 0xFFFF, 0x906E, "X.25, HDLC, PPP, IrDA" },
		{ "CRC-16/MCRF4XX", 16, 0x1021, 0xFFFF, true, true, 0x0000, 0x6F91, "MCRF4xx RFID, MAVLink" },
		{ "CRC-16/GENIBUS", 16, 0x1021, 0xFFFF, false, false, 0xFFFF, 0xD64E, "GENIbus, EPC Gen2" },
		{ "CRC-16/SPI-FUJITSU", 16, 0x1021, 0x1D0F, false, false, 0x0000, 0xE5CC, "\"AUG-CCITT\"" },
		{ "CRC-16/USB", 16, 0x8005, 0xFFFF, true, true, 0xFFFF, 0xB4C8, "USB data packets" },
		{ "CRC-16/MAXIM-DOW", 16, 0x8005, 0x0000, true, true, 0xFFFF, 0x44C2, "Dallas/Maxim 1-Wire" },
		{ "CRC-16/UMTS", 16, 0x8005, 0x0000, false, false, 0x0000, 0xFEE8, "\"BUYPASS\", UMTS" },
		{ "CRC-16/CMS", 16, 0x8005, 0xFFFF, false, false, 0x0000, 0xAEE7, "CMS" },
		{ "CRC-16/DDS-110", 16, 0x8005, 0x800D, false, false, 0x0000, 0x9ECF, "ELV DDS-110" },
		{ "CRC-16/DNP", 16, 0x3D65, 0x0000, true, true, 0xFFFF, 0xEA82, "DNP3" },
		{ "CRC-16/EN-13757", 16, 0x3D65, 0x0000, false, false, 0xFFFF, 0xC2B7, "Wireless M-Bus (EN 13757)" },
		{ "CRC-16/PROFIBUS", 16, 0x1DCF, 0xFFFF, false, false, 0xFFFF, 0xA819, "PROFIBUS" },
		{ "CRC-16/T10-DIF", 16, 0x8BB7, 0x0000, false, false, 0x0000, 0xD0DB, "SCSI T10 DIF" },
		{ "CRC-16/TELEDISK", 16, 0xA097, 0x0000, false, false, 0x0000, 0x0FB3, "Teledisk" },
		{ "CRC-24/OPENPGP", 24, 0x864CFB, 0xB704CE, false, false, 0x000000, 0x21CF02, "OpenPGP armor" },
		{ "CRC-24/BLE", 24, 0x00065B, 0x555555, true, true, 0x000000, 0xC25A56, "Bluetooth Low Energy" },
		{ "CRC-32/ISO-HDLC", 32, 0x04C11DB7, 0xFFFFFFFF, true, true, 0xFFFFFFFF, 0xCBF43926, "\"CRC-32\": Ethernet, ZIP, PNG" },
		{ "CRC-32/ISCSI", 32, 0x1EDC6F41, 0xFFFFFFFF, true, true, 0xFFFFFFFF, 0xE3069283, "\"CRC-32C\": iSCSI, SCTP, ext4" },
		{ "CRC-32/BZIP2", 32, 0x04C11DB7, 0xFFFFFFFF, false, false, 0xFFFFFFFF, 0xFC891918, "bzip2, AAL5" },
		{ "CRC-32/MPEG-2", 32, 0x04C11DB7, 0xFFFFFFFF, false, false, 0x00000000, 0x0376E6E7, "MPEG-2, STM32 CRC unit (default)" },
		{ "CRC-32/CKSUM", 32, 0x04C11DB7, 0x00000000, false, false, 0xFFFFFFFF, 0x765E7680, "POSIX cksum" },
		{ "CRC-32/JAMCRC", 32, 0x04C11DB7, 0xFFFFFFFF, true, true, 0x00000000, 0x340BC6D9, "JAMCRC" },
		{ "CRC-32/AUTOSAR", 32, 0xF4ACFB13, 0xFFFFFFFF, true, true, 0xFFFFFFFF, 0x1697D06A, "AUTOSAR E2E" },
		{ "CRC-64/ECMA-182", 64, 0x42F0E1EBA9EA3693ull, 0, false, false, 0, 0x6C40DF5F0B497347ull, "ECMA-182, DLT-1" },
		{ "CRC-64/XZ", 64, 0x42F0E1EBA9EA3693ull, ~0ull, true, true, ~0ull, 0x995DC9BBDF1939FAull, "xz, \"CRC-64/GO-ECMA\"" },
		{ "CRC-64/GO-ISO", 64, 0x000000000000001Bull, ~0ull, true, true, ~0ull, 0xB90956C775A41001ull, "ISO 3309 (HDLC)" },
	};
	return list;
}

const std::vector<SumSpec>& sumCatalogue() {
	static const std::vector<SumSpec> list = {
		{ "XOR (BCC)", 8, &xorSum, "Block Check Character: Omron, many PLC and meter protocols" },
		{ "SUM8", 8, &sum8, "8-bit sum, modulo 256" },
		{ "SUM8, two's complement (LRC)", 8, &sum8Twos, "Modbus ASCII LRC, Intel HEX" },
		{ "SUM8, ones' complement", 8, &sum8Ones, "inverted 8-bit sum" },
		{ "SUM8 with carry, inverted (LIN)", 8, &sumCarryInv, "LIN classic / enhanced checksum" },
		{ "SUM16", 16, &sum16, "16-bit sum, modulo 65536" },
		{ "SUM32", 32, &sum32, "32-bit sum" },
		{ "Internet checksum (RFC 1071)", 16, &internet16, "IPv4, UDP, TCP, ICMP" },
		{ "Fletcher-16", 16, &fletcher16, "Fletcher's checksum" },
		{ "Adler-32", 32, &adler32, "zlib" },
	};
	return list;
}

std::vector<uint8_t> toBytesBE(uint64_t value, int width) {
	const int bytes = (std::clamp(width, 1, 64) + 7) / 8;
	std::vector<uint8_t> out;
	for (int i = bytes; i-- > 0;) out.push_back(static_cast<uint8_t>(value >> (8 * i)));
	return out;
}

std::vector<ChecksumResult> allChecksums(const std::vector<uint8_t>& data, size_t from, size_t to) {
	to = std::min(to, data.size());
	from = std::min(from, to);
	std::vector<ChecksumResult> out;
	// Does the message end with the checksum of what is before it (from the start of the range)?
	auto trailing = [&](auto&& compute, int width) -> std::string {
		const size_t k = static_cast<size_t>((width + 7) / 8);
		if (data.size() < from + k + 1) return {};
		const std::vector<uint8_t> be = toBytesBE(compute(data.data() + from, data.size() - k - from), width);
		const std::vector<uint8_t> tail(data.end() - static_cast<std::ptrdiff_t>(k), data.end());
		if (tail == be) return "BE";
		if (std::equal(tail.begin(), tail.end(), be.rbegin())) return "LE";
		return {};
	};
	for (const SumSpec& s : sumCatalogue()) {
		ChecksumResult r{ s.name, s.width, s.compute(data.data() + from, to - from), s.usedBy, {} };
		r.trailing = trailing([&](const uint8_t* d, size_t n) { return s.compute(d, n); }, s.width);
		out.push_back(std::move(r));
	}
	for (const CrcSpec& c : crcCatalogue()) {
		ChecksumResult r{ c.name, c.width, crc(c, data.data() + from, to - from), c.usedBy, {} };
		r.trailing = trailing([&](const uint8_t* d, size_t n) { return crc(c, d, n); }, c.width);
		out.push_back(std::move(r));
	}
	return out;
}

// ------------------------------------------------------------------------------------------------
// Numbers
// ------------------------------------------------------------------------------------------------

int numberSize(NumberType type) {
	switch (type) {
	case NumberType::Int8: case NumberType::UInt8: return 1;
	case NumberType::Int16: case NumberType::UInt16: case NumberType::Float16: case NumberType::Bcd16: return 2;
	case NumberType::Int24: case NumberType::UInt24: return 3;
	case NumberType::Int32: case NumberType::UInt32: case NumberType::Float32: case NumberType::Bcd32: return 4;
	case NumberType::Int64: case NumberType::UInt64: case NumberType::Float64: return 8;
	}
	return 1;
}

const char* numberTypeName(NumberType type) {
	switch (type) {
	case NumberType::Int8: return "Int8";
	case NumberType::UInt8: return "UInt8";
	case NumberType::Int16: return "Int16";
	case NumberType::UInt16: return "UInt16";
	case NumberType::Int24: return "Int24";
	case NumberType::UInt24: return "UInt24";
	case NumberType::Int32: return "Int32";
	case NumberType::UInt32: return "UInt32";
	case NumberType::Int64: return "Int64";
	case NumberType::UInt64: return "UInt64";
	case NumberType::Float16: return "Float16 (IEEE 754 half)";
	case NumberType::Float32: return "Float32 (IEEE 754 single)";
	case NumberType::Float64: return "Float64 (IEEE 754 double)";
	case NumberType::Bcd16: return "BCD, 2 bytes";
	case NumberType::Bcd32: return "BCD, 4 bytes";
	}
	return "";
}

const std::vector<NumberType>& numberTypes() {
	static const std::vector<NumberType> all = { NumberType::Int8, NumberType::UInt8, NumberType::Int16, NumberType::UInt16,
		NumberType::Int24, NumberType::UInt24, NumberType::Int32, NumberType::UInt32, NumberType::Int64, NumberType::UInt64,
		NumberType::Float16, NumberType::Float32, NumberType::Float64, NumberType::Bcd16, NumberType::Bcd32 };
	return all;
}

std::vector<uint8_t> toBigEndian(const uint8_t* bytes, size_t size, ByteOrder order) {
	std::vector<uint8_t> v(bytes, bytes + size);
	auto swapPairs = [&v] { for (size_t i = 0; i + 1 < v.size(); i += 2) std::swap(v[i], v[i + 1]); };
	switch (order) {
	case ByteOrder::BigEndian: break;
	case ByteOrder::LittleEndian: std::reverse(v.begin(), v.end()); break;
	case ByteOrder::BigByteSwap: if (size > 1) swapPairs(); break;
	case ByteOrder::LittleByteSwap:
		// CDAB: the words come in reverse order, each word's bytes big-endian.
		if (size > 2) { std::reverse(v.begin(), v.end()); swapPairs(); }
		break;
	}
	return v;
}

std::vector<uint8_t> fromBigEndian(const std::vector<uint8_t>& bigEndian, ByteOrder order) {
	// Every order is its own inverse (reversing, swapping pairs, or both).
	return toBigEndian(bigEndian.data(), bigEndian.size(), order);
}

double halfToDouble(uint16_t bits) {
	const int sign = (bits >> 15) & 1;
	const int exponent = (bits >> 10) & 0x1F;
	const int mantissa = bits & 0x3FF;
	double value;
	if (exponent == 0) value = std::ldexp(mantissa, -24);
	else if (exponent == 31) value = mantissa ? std::numeric_limits<double>::quiet_NaN() : std::numeric_limits<double>::infinity();
	else value = std::ldexp(mantissa + 1024, exponent - 25);
	return sign ? -value : value;
}

namespace {
	uint16_t doubleToHalf(double value) {
		const uint16_t sign = std::signbit(value) ? 0x8000 : 0;
		value = std::fabs(value);
		if (std::isnan(value)) return 0x7E00;
		if (value >= 65520.0) return sign | 0x7C00; // rounds to infinity
		if (value < std::ldexp(1.0, -25)) return sign;
		int exp = 0;
		std::frexp(value, &exp); // value = m * 2^exp, m in [0.5, 1)
		int e = exp - 1 + 15;    // biased exponent of 1.xxx * 2^(exp-1)
		if (e <= 0) return static_cast<uint16_t>(sign | static_cast<uint16_t>(std::lround(value / std::ldexp(1.0, -24)))); // subnormal
		long m = std::lround((value / std::ldexp(1.0, exp - 1) - 1.0) * 1024.0);
		if (m == 1024) { m = 0; ++e; }
		if (e >= 31) return sign | 0x7C00;
		return static_cast<uint16_t>(sign | (e << 10) | m);
	}
}

std::string formatDouble(double value, int digits) {
	if (std::isnan(value)) return "NaN";
	if (std::isinf(value)) return value > 0 ? "+Inf" : "-Inf";
	char buf[64];
	std::snprintf(buf, sizeof buf, "%.*g", digits, value);
	return buf;
}

NumberValue readNumber(const std::vector<uint8_t>& data, size_t offset, NumberType type, ByteOrder order) {
	NumberValue r{ type, false, {}, {}, 0 };
	const size_t n = static_cast<size_t>(numberSize(type));
	if (offset > data.size() || data.size() - offset < n) return r;
	const std::vector<uint8_t> be = toBigEndian(data.data() + offset, n, order);
	uint64_t u = 0;
	for (uint8_t b : be) u = (u << 8) | b;
	r.hex = Utils::Hex::bytesToString(be, "");
	r.available = true;
	auto signedValue = [&](int bits) {
		if (bits == 64) return static_cast<int64_t>(u);
		const uint64_t sign = uint64_t{ 1 } << (bits - 1);
		return static_cast<int64_t>((u ^ sign) - sign);
	};
	switch (type) {
	case NumberType::Int8: case NumberType::Int16: case NumberType::Int24: case NumberType::Int32: case NumberType::Int64: {
		const int64_t v = signedValue(static_cast<int>(n * 8));
		r.text = std::to_string(v);
		r.numeric = static_cast<double>(v);
		break;
	}
	case NumberType::UInt8: case NumberType::UInt16: case NumberType::UInt24: case NumberType::UInt32: case NumberType::UInt64:
		r.text = std::to_string(u);
		r.numeric = static_cast<double>(u);
		break;
	case NumberType::Float16:
		r.numeric = halfToDouble(static_cast<uint16_t>(u));
		r.text = formatDouble(r.numeric, 5);
		break;
	case NumberType::Float32:
		r.numeric = Utils::Bits::floatFromBits(static_cast<uint32_t>(u));
		r.text = formatDouble(r.numeric, 9);
		break;
	case NumberType::Float64:
		r.numeric = Utils::Bits::doubleFromBits(u);
		r.text = formatDouble(r.numeric, 17);
		break;
	case NumberType::Bcd16: case NumberType::Bcd32: {
		uint64_t v = 0;
		for (uint8_t b : be) {
			if ((b >> 4) > 9 || (b & 0x0F) > 9) { r.available = false; r.text.clear(); return r; }
			v = v * 100 + (b >> 4) * 10 + (b & 0x0F);
		}
		r.text = std::to_string(v);
		r.numeric = static_cast<double>(v);
		break;
	}
	}
	return r;
}

std::optional<std::vector<uint8_t>> encodeNumber(const std::string& textIn, NumberType type, ByteOrder order, std::string* error) {
	auto fail = [error](const char* why) -> std::optional<std::vector<uint8_t>> {
		if (error) *error = why;
		return std::nullopt;
	};
	std::string text = textIn;
	text.erase(std::remove_if(text.begin(), text.end(), [](char c) { return c == ' ' || c == '\t' || c == '_'; }), text.end());
	if (text.empty()) return fail("empty");
	const int n = numberSize(type);
	uint64_t bits = 0;
	const char* begin = text.c_str();
	char* end = nullptr;
	errno = 0;
	switch (type) {
	case NumberType::Int8: case NumberType::Int16: case NumberType::Int24: case NumberType::Int32: case NumberType::Int64: {
		const long long v = std::strtoll(begin, &end, 0);
		if (*end || errno == ERANGE) return fail("not an integer");
		const int bitsCount = n * 8;
		if (bitsCount < 64) {
			const long long lo = -(1LL << (bitsCount - 1)), hi = (1LL << (bitsCount - 1)) - 1;
			if (v < lo || v > hi) return fail("out of range");
		}
		bits = static_cast<uint64_t>(v) & widthMask(bitsCount);
		break;
	}
	case NumberType::UInt8: case NumberType::UInt16: case NumberType::UInt24: case NumberType::UInt32: case NumberType::UInt64: {
		if (text[0] == '-') return fail("negative");
		const unsigned long long v = std::strtoull(begin, &end, 0);
		if (*end || errno == ERANGE) return fail("not an integer");
		if (n < 8 && v > widthMask(n * 8)) return fail("out of range");
		bits = v;
		break;
	}
	case NumberType::Float16: case NumberType::Float32: case NumberType::Float64: {
		const double v = std::strtod(begin, &end);
		if (*end) return fail("not a number");
		if (type == NumberType::Float16) bits = doubleToHalf(v);
		else if (type == NumberType::Float32) bits = Utils::Bits::bitsFromFloat(static_cast<float>(v));
		else bits = Utils::Bits::bitsFromDouble(v);
		break;
	}
	case NumberType::Bcd16: case NumberType::Bcd32: {
		if (text.size() > static_cast<size_t>(n * 2)) return fail("too many digits");
		for (char c : text) {
			if (c < '0' || c > '9') return fail("only digits 0-9");
			bits = (bits << 4) | static_cast<uint64_t>(c - '0');
		}
		break;
	}
	}
	std::vector<uint8_t> be;
	for (int i = n; i-- > 0;) be.push_back(static_cast<uint8_t>(bits >> (8 * i)));
	return fromBigEndian(be, order);
}

std::vector<size_t> findAll(const std::vector<uint8_t>& data, const std::vector<uint8_t>& needle) {
	std::vector<size_t> out;
	if (needle.empty() || needle.size() > data.size()) return out;
	for (auto it = data.begin(); (it = std::search(it, data.end(), needle.begin(), needle.end())) != data.end(); ++it)
		out.push_back(static_cast<size_t>(it - data.begin()));
	return out;
}

// ------------------------------------------------------------------------------------------------
// Frames
// ------------------------------------------------------------------------------------------------

std::string modbusFunctionName(uint8_t f) {
	switch (f) {
	case 0x01: return "Read Coils";
	case 0x02: return "Read Discrete Inputs";
	case 0x03: return "Read Holding Registers";
	case 0x04: return "Read Input Registers";
	case 0x05: return "Write Single Coil";
	case 0x06: return "Write Single Register";
	case 0x07: return "Read Exception Status";
	case 0x08: return "Diagnostics";
	case 0x0B: return "Get Comm Event Counter";
	case 0x0C: return "Get Comm Event Log";
	case 0x0F: return "Write Multiple Coils";
	case 0x10: return "Write Multiple Registers";
	case 0x11: return "Report Server ID";
	case 0x14: return "Read File Record";
	case 0x15: return "Write File Record";
	case 0x16: return "Mask Write Register";
	case 0x17: return "Read/Write Multiple Registers";
	case 0x18: return "Read FIFO Queue";
	case 0x2B: return "Encapsulated Interface Transport";
	default: return {};
	}
}

namespace {
	std::string hex8(uint8_t b) { return "0x" + Utils::Hex::toHex(b); }
	std::string hex16(uint16_t w) { return "0x" + Utils::Hex::toHex(w); }

	const char* modbusExceptionName(uint8_t code) {
		switch (code) {
		case 0x01: return "Illegal Function";
		case 0x02: return "Illegal Data Address";
		case 0x03: return "Illegal Data Value";
		case 0x04: return "Server Device Failure";
		case 0x05: return "Acknowledge";
		case 0x06: return "Server Device Busy";
		case 0x08: return "Memory Parity Error";
		case 0x0A: return "Gateway Path Unavailable";
		case 0x0B: return "Gateway Target Device Failed to Respond";
		default: return "unknown exception";
		}
	}

	/*!
	 * Decodes a Modbus PDU (function code and data) that starts at pdu[0]. where(i, n) gives the
	 * offset / length in the original message of the PDU bytes i..i+n-1 (RTU: +1; ASCII: hex pairs).
	 */
	template <typename Where>
	void decodeModbusPdu(const std::vector<uint8_t>& pdu, Where where, std::vector<FrameField>& out, std::string& summary) {
		if (pdu.empty()) return;
		auto add = [&](const std::string& name, size_t i, size_t n, const std::string& value, int status = 0) {
			const auto [off, len] = where(i, n);
			out.push_back({ name, off, len, value, status });
		};
		auto word = [&](size_t i) { return static_cast<uint16_t>((pdu[i] << 8) | pdu[i + 1]); };
		const uint8_t f = pdu[0];
		if (f & 0x80) {
			const std::string name = modbusFunctionName(static_cast<uint8_t>(f & 0x7F));
			add("Function", 0, 1, hex8(f) + " exception of " + hex8(static_cast<uint8_t>(f & 0x7F)) + (name.empty() ? "" : " " + name), -1);
			if (pdu.size() >= 2) add("Exception code", 1, 1, hex8(pdu[1]) + " " + modbusExceptionName(pdu[1]), -1);
			summary += ", exception";
			return;
		}
		const std::string name = modbusFunctionName(f);
		add("Function", 0, 1, hex8(f) + (name.empty() ? " (unknown)" : " " + name));
		summary += ", " + (name.empty() ? hex8(f) : name);
		const size_t n = pdu.size() - 1; // data bytes after the function code
		switch (f) {
		case 0x01: case 0x02: case 0x03: case 0x04:
			if (n == 4) {
				add("Starting address (request)", 1, 2, std::to_string(word(1)) + " (" + hex16(word(1)) + ")");
				add("Quantity", 3, 2, std::to_string(word(3)));
				summary += " request";
			}
			else if (n >= 1 && pdu[1] == n - 1) {
				add("Byte count (response)", 1, 1, std::to_string(pdu[1]));
				if (f >= 0x03) {
					for (size_t i = 2; i + 1 < pdu.size(); i += 2)
						add("Register " + std::to_string((i - 2) / 2), i, 2, std::to_string(word(i)) + " (" + hex16(word(i)) + ", signed " + std::to_string(static_cast<int16_t>(word(i))) + ")");
				}
				else {
					for (size_t i = 2; i < pdu.size(); ++i)
						add("Status byte " + std::to_string(i - 2), i, 1, Utils::Hex::toBinary(pdu[i], 4) + " (bit 0 = lowest address)");
				}
				summary += " response";
			}
			else add("Data", 1, n, Utils::Hex::bytesToString(pdu.data() + 1, n), -1);
			break;
		case 0x05: case 0x06:
			if (n == 4) {
				add("Address", 1, 2, std::to_string(word(1)) + " (" + hex16(word(1)) + ")");
				if (f == 0x05) add("Value", 3, 2, word(3) == 0xFF00 ? "ON (0xFF00)" : word(3) == 0 ? "OFF (0x0000)" : hex16(word(3)) + " - not valid", word(3) == 0xFF00 || word(3) == 0 ? 0 : -1);
				else add("Value", 3, 2, std::to_string(word(3)) + " (" + hex16(word(3)) + ", signed " + std::to_string(static_cast<int16_t>(word(3))) + ")");
			}
			else add("Data", 1, n, Utils::Hex::bytesToString(pdu.data() + 1, n), -1);
			break;
		case 0x0F: case 0x10:
			if (n == 4) {
				add("Starting address (response)", 1, 2, std::to_string(word(1)) + " (" + hex16(word(1)) + ")");
				add("Quantity", 3, 2, std::to_string(word(3)));
				summary += " response";
			}
			else if (n >= 5 && pdu[5] == n - 5) {
				add("Starting address (request)", 1, 2, std::to_string(word(1)) + " (" + hex16(word(1)) + ")");
				add("Quantity", 3, 2, std::to_string(word(3)));
				add("Byte count", 5, 1, std::to_string(pdu[5]));
				if (f == 0x10)
					for (size_t i = 6; i + 1 < pdu.size(); i += 2) add("Value " + std::to_string((i - 6) / 2), i, 2, std::to_string(word(i)) + " (" + hex16(word(i)) + ")");
				else
					for (size_t i = 6; i < pdu.size(); ++i) add("Coils byte " + std::to_string(i - 6), i, 1, Utils::Hex::toBinary(pdu[i], 4));
				summary += " request";
			}
			else add("Data", 1, n, Utils::Hex::bytesToString(pdu.data() + 1, n), -1);
			break;
		default:
			if (n) add("Data", 1, n, Utils::Hex::bytesToString(pdu.data() + 1, n));
			break;
		}
	}

	DecodedFrame decodeModbusRtu(const std::vector<uint8_t>& d) {
		DecodedFrame r;
		r.protocol = FrameProtocol::ModbusRtu;
		if (d.size() < 4) {
			r.summary = "Modbus RTU: too short (at least address, function and CRC: 4 bytes)";
			return r;
		}
		const uint16_t want = Utils::Checksum::crc16Modbus(d.data(), d.size() - 2);
		const uint16_t got = static_cast<uint16_t>(d[d.size() - 2] | (d[d.size() - 1] << 8));
		r.valid = want == got;
		const uint8_t addr = d[0];
		r.fields.push_back({ "Address", 0, 1, std::to_string(addr) + (addr == 0 ? " (broadcast)" : addr > 247 ? " (reserved)" : ""), addr > 247 ? -1 : 0 });
		r.summary = "Modbus RTU: address " + std::to_string(addr);
		const std::vector<uint8_t> pdu(d.begin() + 1, d.end() - 2);
		decodeModbusPdu(pdu, [](size_t i, size_t n) { return std::pair<size_t, size_t>(i + 1, n); }, r.fields, r.summary);
		r.fields.push_back({ "CRC-16/MODBUS (low byte first)", d.size() - 2, 2, hex16(got) + (r.valid ? " correct" : " wrong, expected " + hex16(want) + " = " +
			Utils::Hex::toHex(static_cast<uint8_t>(want & 0xFF)) + " " + Utils::Hex::toHex(static_cast<uint8_t>(want >> 8))), r.valid ? 1 : -1 });
		r.summary += r.valid ? ", CRC correct" : ", CRC wrong";
		return r;
	}

	int hexValue(uint8_t c) {
		if (c >= '0' && c <= '9') return c - '0';
		if (c >= 'A' && c <= 'F') return c - 'A' + 10;
		if (c >= 'a' && c <= 'f') return c - 'a' + 10;
		return -1;
	}

	DecodedFrame decodeModbusAscii(const std::vector<uint8_t>& d) {
		DecodedFrame r;
		r.protocol = FrameProtocol::ModbusAscii;
		if (d.empty() || d[0] != ':') {
			r.summary = "Modbus ASCII: does not start with ':'";
			return r;
		}
		size_t end = d.size();
		const bool crlf = end >= 3 && d[end - 2] == '\r' && d[end - 1] == '\n';
		if (crlf) end -= 2;
		r.fields.push_back({ "Start", 0, 1, "':'", 1 });
		std::vector<uint8_t> bytes;
		size_t i = 1;
		for (; i + 1 < end; i += 2) {
			const int hi = hexValue(d[i]), lo = hexValue(d[i + 1]);
			if (hi < 0 || lo < 0) break;
			bytes.push_back(static_cast<uint8_t>(hi * 16 + lo));
		}
		if (i != end || bytes.size() < 3) {
			r.summary = "Modbus ASCII: not pairs of hex digits after ':'";
			r.fields.push_back({ "Data", 1, end - 1, "not hex pairs", -1 });
			return r;
		}
		const uint8_t lrc = bytes.back();
		const uint8_t want = Utils::Checksum::twosComplement8(bytes.data(), bytes.size() - 1);
		r.valid = lrc == want && crlf;
		auto where = [](size_t b, size_t n) { return std::pair<size_t, size_t>(1 + 2 * b, 2 * n); };
		r.fields.push_back({ "Address", 1, 2, std::to_string(bytes[0]), 0 });
		r.summary = "Modbus ASCII: address " + std::to_string(bytes[0]);
		const std::vector<uint8_t> pdu(bytes.begin() + 1, bytes.end() - 1);
		decodeModbusPdu(pdu, [&](size_t b, size_t n) { return where(b + 1, n); }, r.fields, r.summary);
		r.fields.push_back({ "LRC", 1 + 2 * (bytes.size() - 1), 2, hex8(lrc) + (lrc == want ? " correct" : " wrong, expected " + hex8(want)), lrc == want ? 1 : -1 });
		r.fields.push_back({ "End CR LF", end, crlf ? 2u : 0u, crlf ? "present" : "missing", crlf ? 1 : -1 });
		r.summary += lrc == want ? ", LRC correct" : ", LRC wrong";
		return r;
	}

	DecodedFrame decodeNmea(const std::vector<uint8_t>& d) {
		DecodedFrame r;
		r.protocol = FrameProtocol::Nmea0183;
		if (d.empty() || (d[0] != '$' && d[0] != '!')) {
			r.summary = "NMEA 0183: does not start with '$' or '!'";
			return r;
		}
		size_t end = d.size();
		const bool crlf = end >= 2 && d[end - 2] == '\r' && d[end - 1] == '\n';
		if (crlf) end -= 2;
		const auto star = std::find(d.begin(), d.begin() + static_cast<std::ptrdiff_t>(end), '*');
		const size_t starPos = static_cast<size_t>(star - d.begin());
		uint8_t sum = 0;
		for (size_t i = 1; i < starPos; ++i) sum ^= d[i];
		r.fields.push_back({ "Start", 0, 1, std::string("'") + static_cast<char>(d[0]) + "'", 1 });
		// Fields between the start and '*'.
		std::vector<std::pair<size_t, size_t>> parts;
		size_t s = 1;
		for (size_t i = 1; i <= starPos; ++i)
			if (i == starPos || d[i] == ',') { parts.push_back({ s, i - s }); s = i + 1; }
		const std::string address = parts.empty() ? std::string() : std::string(d.begin() + 1, d.begin() + 1 + static_cast<std::ptrdiff_t>(parts[0].second));
		const std::string type = address.size() >= 3 ? address.substr(address.size() - 3) : address;
		static const char* gga[] = { "UTC time", "Latitude", "N/S", "Longitude", "E/W", "Fix quality", "Satellites", "HDOP", "Altitude", "Unit", "Geoid separation", "Unit", "DGPS age", "DGPS station" };
		static const char* rmc[] = { "UTC time", "Status (A = valid)", "Latitude", "N/S", "Longitude", "E/W", "Speed (knots)", "Course (degrees)", "Date (ddmmyy)", "Magnetic variation", "E/W", "Mode" };
		for (size_t p = 0; p < parts.size(); ++p) {
			const std::string text(d.begin() + static_cast<std::ptrdiff_t>(parts[p].first), d.begin() + static_cast<std::ptrdiff_t>(parts[p].first + parts[p].second));
			std::string name = p == 0 ? "Talker + sentence" : "Field " + std::to_string(p);
			if (p > 0 && type == "GGA" && p - 1 < std::size(gga)) name += " - " + std::string(gga[p - 1]);
			if (p > 0 && type == "RMC" && p - 1 < std::size(rmc)) name += " - " + std::string(rmc[p - 1]);
			r.fields.push_back({ name, parts[p].first, parts[p].second, text.empty() ? "(empty)" : text, 0 });
		}
		bool sumOk = false;
		if (starPos + 2 < end + 1 && starPos + 2 <= end - 0 && starPos < end) {
			const int hi = starPos + 1 < end ? hexValue(d[starPos + 1]) : -1;
			const int lo = starPos + 2 < end ? hexValue(d[starPos + 2]) : -1;
			if (hi >= 0 && lo >= 0) {
				sumOk = (hi * 16 + lo) == sum;
				r.fields.push_back({ "Checksum (XOR)", starPos + 1, 2, hex8(static_cast<uint8_t>(hi * 16 + lo)) + (sumOk ? " correct" : " wrong, expected " + hex8(sum)), sumOk ? 1 : -1 });
			}
			else r.fields.push_back({ "Checksum (XOR)", starPos, end - starPos, "not two hex digits", -1 });
		}
		else r.fields.push_back({ "Checksum (XOR)", end, 0, "missing (optional in some sentences), computed " + hex8(sum), 0 });
		r.fields.push_back({ "End CR LF", end, crlf ? 2u : 0u, crlf ? "present" : "missing", crlf ? 1 : -1 });
		r.valid = sumOk && crlf;
		r.summary = "NMEA 0183: " + (address.empty() ? std::string("?") : address) + (sumOk ? ", checksum correct" : ", checksum not correct");
		return r;
	}

	DecodedFrame decodeText(const std::vector<uint8_t>& d) {
		DecodedFrame r;
		r.protocol = FrameProtocol::Text;
		r.valid = true;
		size_t printable = 0;
		for (size_t i = 0; i < d.size(); ++i) {
			const uint8_t b = d[i];
			const bool p = b >= 0x20 && b < 0x7F;
			printable += p ? 1 : 0;
			std::string v = Utils::Hex::toHex(b) + "  " + std::to_string(b) + "  " + Utils::Hex::toBinary(b, 4);
			if (p) v += std::string("  '") + static_cast<char>(b) + "'";
			r.fields.push_back({ "Byte " + std::to_string(i), i, 1, v, 0 });
		}
		r.summary = std::to_string(d.size()) + " bytes, " + std::to_string(printable) + " printable";
		return r;
	}
}

DecodedFrame decodeFrame(const std::vector<uint8_t>& data, FrameProtocol protocol) {
	switch (protocol) {
	case FrameProtocol::ModbusRtu: return decodeModbusRtu(data);
	case FrameProtocol::ModbusAscii: return decodeModbusAscii(data);
	case FrameProtocol::Nmea0183: return decodeNmea(data);
	case FrameProtocol::Text: return decodeText(data);
	case FrameProtocol::Auto: break;
	}
	if (!data.empty() && data[0] == ':') {
		DecodedFrame f = decodeModbusAscii(data);
		if (f.valid) return f;
	}
	if (!data.empty() && (data[0] == '$' || data[0] == '!')) {
		DecodedFrame f = decodeNmea(data);
		if (f.valid) return f;
	}
	if (DecodedFrame f = decodeModbusRtu(data); f.valid) return f;
	return decodeText(data);
}

} // namespace Analysis
