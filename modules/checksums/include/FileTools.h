/*
 * Copyright (C) 2026 Coga Fation
 * SPDX-License-Identifier: LicenseRef-Proprietary-CogaFation
 * This file is part of wxHexLab - see LICENSE.md.
 */

#pragma once

#include "Document.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

/*!
 * \file FileTools.h
 * \brief File compare, split, join and shredder.
 */
namespace hexlab {

/*! \brief Result of compare(). */
struct CompareResult {
	std::vector<Range> differences; /*!< runs of different bytes (offsets valid in both) */
	uint64_t differentBytes = 0;    /*!< bytes that differ inside the common length */
	uint64_t sizeA = 0, sizeB = 0;  /*!< sizes; the tail of the longer one is not in differences */
	bool truncated = false;         /*!< more runs than maxRanges */
	bool cancelled = false;         /*!< stopped by the progress callback */
	bool identical() const { return differentBytes == 0 && sizeA == sizeB; }
};

/*! \brief Compares a and b byte by byte (at most maxRanges runs are listed; counting goes on). */
CompareResult compare(const Document& a, const Document& b, size_t maxRanges = 100000, const Progress& progress = {});

/*!
 * \brief Splits file into parts of partSize bytes: "<outputDir>/<file name>.001", ".002"...
 * Returns the parts written (empty on error).
 */
std::vector<std::filesystem::path> splitFile(const std::filesystem::path& file, uint64_t partSize, const std::filesystem::path& outputDir, std::string& error, const Progress& progress = {});
/*! \brief The parts of a split file, in order, starting from its first part ("name.001"). */
std::vector<std::filesystem::path> findSplitParts(const std::filesystem::path& firstPart);
/*! \brief Joins parts (in the given order) into output. */
bool joinFiles(const std::vector<std::filesystem::path>& parts, const std::filesystem::path& output, std::string& error, const Progress& progress = {});

/*!
 * \brief How the shredder overwrites. The standards describe overwrite patterns for magnetic disks;
 * none of them is a certification of this program, and on SSDs, flash memory and copy-on-write or
 * journaling file systems old copies of the data can survive any overwrite.
 */
enum class ShredMethod {
	Zeros,       /*!< 1 pass: 00 */
	Random,      /*!< 1 pass: random */
	Nist80088,   /*!< NIST SP 800-88 Rev. 1 "Clear" for magnetic media: 1 pass 00 */
	Dod3,        /*!< US DoD 5220.22-M (E), 3 passes: 00, FF, random */
	Dod7,        /*!< US DoD 5220.22-M (ECE), 7 passes: DoD 3-pass, random, DoD 3-pass */
	BsiVsitr,    /*!< German BSI VSITR, 7 passes: 00 FF 00 FF 00 FF AA */
	Gutmann,     /*!< Peter Gutmann, 35 passes: 4 random, 27 fixed patterns, 4 random */
	Count
};
/*! \brief Display name. */
const char* shredMethodName(ShredMethod m);
/*! \brief Number of overwrite passes. */
size_t shredPassCount(ShredMethod m);

/*! \brief One overwrite pass: the pattern bytes repeated over the whole file, or an empty vector
 *  for a pass of random bytes. A pattern may be any length (it repeats from the file start). */
using ShredPass = std::vector<uint8_t>;
/*! \brief The overwrite passes of a predefined method - the starting point for a custom list. */
std::vector<ShredPass> shredPasses(ShredMethod m);
/*! \brief A pass as text: "random", or the pattern in hex, e.g. "00", "FF", "92 49 24". */
std::string shredPassLabel(const ShredPass& pass);
/*! \brief Serialises passes to one settings string: passes joined by ';', random written as "R",
 *  e.g. "00;FF;R". */
std::string shredPassesToString(const std::vector<ShredPass>& passes);
/*! \brief Parses what shredPassesToString() wrote; blank or malformed tokens are skipped. */
std::vector<ShredPass> shredPassesFromString(const std::string& text);

/*!
 * \brief Overwrites the file in place, forces it to the disk after each pass, renames it to a
 * random name and deletes it. SSDs and copy-on-write file systems may keep old copies elsewhere.
 */
bool shredFile(const std::filesystem::path& file, ShredMethod method, std::string& error, const Progress& progress = {});
/*! \brief As above, but with an explicit list of passes (fails if the list is empty). */
bool shredFile(const std::filesystem::path& file, const std::vector<ShredPass>& passes, std::string& error, const Progress& progress = {});

/*! \brief One file found in a folder to shred. */
struct FolderEntry {
	std::filesystem::path path; /*!< full path */
	uint64_t size = 0;          /*!< bytes */
	bool risky = false;         /*!< extension of a program, driver, library or system file */
};
/*! \brief Every regular file below folder (recursive; symbolic links are listed, never followed). */
std::vector<FolderEntry> listFolder(const std::filesystem::path& folder, std::string& error);
/*! \brief True for extensions whose loss can break the operating system or programs (.sys, .dll, .so, .exe...). */
bool isRiskyExtension(const std::filesystem::path& file);
/*!
 * \brief Folders that are never shredded: the root of a drive, the system and program folders,
 * the user's home folder itself. Returns the reason, empty if the folder is allowed.
 */
std::string protectedFolderReason(const std::filesystem::path& folder);

/*! \brief Result of one file of shredFolder(). */
struct ShredResult {
	std::filesystem::path path; /*!< the file */
	bool ok = false;            /*!< overwritten and deleted */
	std::string error;          /*!< why not ("locked or in use", "read-only", ...) */
};
/*!
 * \brief Shreds every file of the list, then removes the folders left empty (deepest first) and
 * the folder itself if empty. Symbolic links are deleted, never followed. Goes on after a failure.
 */
std::vector<ShredResult> shredFolder(const std::filesystem::path& folder, const std::vector<FolderEntry>& files, ShredMethod method, const Progress& progress = {});
/*! \brief As above, but with an explicit list of passes. */
std::vector<ShredResult> shredFolder(const std::filesystem::path& folder, const std::vector<FolderEntry>& files, const std::vector<ShredPass>& passes, const Progress& progress = {});

} // namespace hexlab
