/*
 * Copyright (C) 2026 Coga Fation
 * SPDX-License-Identifier: LicenseRef-Proprietary-CogaFation
 * This file is part of wxHexLab - see LICENSE.md.
 */

#pragma once

#include "Document.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

/*!
 * \file Checksum.h
 * \brief Checksums and hashes of a document range, computed in one streaming pass.
 */
namespace hexlab {

/*! \brief The algorithms offered. */
enum class Algorithm {
	Sum8, Sum16, Sum32, Xor8,
	Crc8, Crc16Arc, Crc16Modbus, Crc16CcittFalse, Crc16Xmodem,
	Crc32, Crc32C, Crc64Ecma, Crc64Xz,
	Adler32,
	Md5, Sha1, Sha256, Sha384, Sha512,
	Count
};

/*! \brief An algorithm fed in pieces. */
class Hasher {
public:
	virtual ~Hasher() = default;
	/*! \brief Adds n bytes. */
	virtual void update(const uint8_t* data, size_t n) = 0;
	/*! \brief The result (big-endian bytes, as usually written). Call once. */
	virtual std::vector<uint8_t> finish() = 0;
};

/*! \brief Display name ("CRC-32", "SHA-256"). */
const char* algorithmName(Algorithm a);
/*! \brief A new hasher for a. */
std::unique_ptr<Hasher> makeHasher(Algorithm a);
/*! \brief Bytes as upper-case hex without separators. */
std::string toHexString(const std::vector<uint8_t>& bytes);
/*! \brief One algorithm over a byte block (tests, small data). */
std::vector<uint8_t> checksum(Algorithm a, const uint8_t* data, size_t n);
/*!
 * \brief Several algorithms over a document range in one pass (whole document if range.length == 0).
 * Returns an empty vector if cancelled.
 */
std::vector<std::vector<uint8_t>> checksums(const Document& doc, const std::vector<Algorithm>& algorithms, Range range = {}, const Progress& progress = {});

} // namespace hexlab
