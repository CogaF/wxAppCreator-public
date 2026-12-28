/*
 * Copyright (C) 2026 Coga Fation
 * SPDX-License-Identifier: LicenseRef-Proprietary-CogaFation
 * This file is part of wxHexLab - see LICENSE.md.
 */

#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <vector>

/*!
 * \file ByteSource.h
 * \brief Random access to the bytes a Document is built on: a file, a memory block, later a disk
 *        or a process. The Document never loads the source: it reads only what is shown or used.
 */
namespace hexlab {

/*!
 * \brief Progress callback for long operations: (done, total) -> false to cancel.
 * total can be 0 when unknown.
 */
using Progress = std::function<bool(uint64_t done, uint64_t total)>;

/*! \brief A source of bytes with random access. */
class ByteSource {
public:
	virtual ~ByteSource() = default;
	/*! \brief Number of bytes. */
	virtual uint64_t size() const = 0;
	/*! \brief Reads up to n bytes at offset; returns how many were read (less only at the end or on error). */
	virtual size_t read(uint64_t offset, uint8_t* buffer, size_t n) = 0;
	/*! \brief True if write() may be used. */
	virtual bool writable() const { return false; }
	/*! \brief Writes n bytes at offset (never changes the size). */
	virtual bool write(uint64_t /*offset*/, const uint8_t* /*data*/, size_t /*n*/) { return false; }
	/*! \brief Pushes buffered writes to the device. */
	virtual bool flush() { return true; }
	/*! \brief True if the size can change (a file can, a disk or a process cannot). */
	virtual bool resizable() const { return true; }
	/*! \brief The file behind the source, empty if there is none. */
	virtual std::filesystem::path path() const { return {}; }
	/*! \brief Name shown to the user (file name, "Untitled", "Disk 0"...). */
	virtual std::string name() const = 0;
	/*! \brief Sector size for devices that can only be read and written in whole sectors (1 otherwise). */
	virtual uint32_t sectorSize() const { return 1; }
	/*! \brief Whether the byte at offset is backed by readable storage (false = unmapped, shown as "??"). */
	virtual bool readable(uint64_t offset) const { return offset < size(); }
};

/*! \brief A file on disk, opened read-write when possible, otherwise read-only. */
class FileSource : public ByteSource {
public:
	/*! \brief Opens path; readOnly forces read-only. Check isOpen() / error() afterwards. */
	explicit FileSource(const std::filesystem::path& path, bool readOnly = false);
	bool isOpen() const { return file_.is_open(); }
	const std::string& error() const { return error_; }

	uint64_t size() const override { return size_; }
	size_t read(uint64_t offset, uint8_t* buffer, size_t n) override;
	bool writable() const override { return writable_; }
	bool write(uint64_t offset, const uint8_t* data, size_t n) override;
	bool flush() override;
	std::filesystem::path path() const override { return path_; }
	std::string name() const override;

	/*! \brief Closes the file (before it is replaced on disk). */
	void close();
	/*! \brief Opens it again (after it was replaced on disk). */
	bool reopen();

private:
	std::filesystem::path path_;
	std::fstream file_;
	uint64_t size_ = 0;
	bool writable_ = false;
	bool readOnlyRequested_ = false;
	std::string error_;
};

/*! \brief Bytes in memory: new documents, imported files, tests. */
class MemorySource : public ByteSource {
public:
	explicit MemorySource(std::vector<uint8_t> bytes = {}, std::string name = "Untitled")
		: bytes_(std::move(bytes)), name_(std::move(name)) {}
	uint64_t size() const override { return bytes_.size(); }
	size_t read(uint64_t offset, uint8_t* buffer, size_t n) override;
	bool writable() const override { return true; }
	bool write(uint64_t offset, const uint8_t* data, size_t n) override;
	std::string name() const override { return name_; }
	const std::vector<uint8_t>& bytes() const { return bytes_; }

private:
	std::vector<uint8_t> bytes_;
	std::string name_;
};

/*! \brief A path as UTF-8 text (u8string() returns std::u8string from C++20 on). */
inline std::string pathUtf8(const std::filesystem::path& p) {
	const auto s = p.u8string();
	return std::string(s.begin(), s.end());
}
/*! \brief A UTF-8 string as a path. */
inline std::filesystem::path utf8Path(const std::string& s) {
#if defined(__cpp_char8_t)
	return std::filesystem::path(std::u8string(s.begin(), s.end()));
#else
	return std::filesystem::u8path(s);
#endif
}

/*! \brief Reads a whole (small) file; empty optional-like result: ok=false. */
bool readWholeFile(const std::filesystem::path& path, std::vector<uint8_t>& out, std::string& error);
/*! \brief Writes bytes to a file, replacing it. */
bool writeWholeFile(const std::filesystem::path& path, const std::vector<uint8_t>& bytes, std::string& error);

} // namespace hexlab
