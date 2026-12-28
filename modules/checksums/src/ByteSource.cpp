/*
 * Copyright (C) 2026 Coga Fation
 * SPDX-License-Identifier: LicenseRef-Proprietary-CogaFation
 * This file is part of wxHexLab - see LICENSE.md.
 */

/*!
 * \file ByteSource.cpp
 * \brief Implementation of ByteSource.h.
 */

#include "ByteSource.h"

#include <algorithm>
#include <cstring>
#include <system_error>

namespace hexlab {

FileSource::FileSource(const std::filesystem::path& path, bool readOnly) : path_(path), readOnlyRequested_(readOnly) {
	reopen();
}

bool FileSource::reopen() {
	close();
	error_.clear();
	std::error_code ec;
	const auto status = std::filesystem::status(path_, ec);
	if (ec || !std::filesystem::is_regular_file(status)) {
		error_ = ec ? ec.message() : "not a regular file";
		return false;
	}
	size_ = std::filesystem::file_size(path_, ec);
	if (ec) { error_ = ec.message(); return false; }
	if (!readOnlyRequested_) {
		file_.open(path_, std::ios::in | std::ios::out | std::ios::binary);
		writable_ = file_.is_open();
	}
	if (!file_.is_open()) {
		file_.clear();
		file_.open(path_, std::ios::in | std::ios::binary);
		writable_ = false;
	}
	if (!file_.is_open()) error_ = "cannot open the file";
	return file_.is_open();
}

void FileSource::close() {
	if (file_.is_open()) file_.close();
	file_.clear();
}

size_t FileSource::read(uint64_t offset, uint8_t* buffer, size_t n) {
	if (!file_.is_open() || offset >= size_) return 0;
	n = static_cast<size_t>(std::min<uint64_t>(n, size_ - offset));
	file_.clear();
	file_.seekg(static_cast<std::streamoff>(offset));
	file_.read(reinterpret_cast<char*>(buffer), static_cast<std::streamsize>(n));
	return static_cast<size_t>(file_.gcount());
}

bool FileSource::write(uint64_t offset, const uint8_t* data, size_t n) {
	if (!writable_ || offset + n > size_) return false;
	file_.clear();
	file_.seekp(static_cast<std::streamoff>(offset));
	file_.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(n));
	return static_cast<bool>(file_);
}

bool FileSource::flush() {
	if (!file_.is_open()) return false;
	file_.flush();
	return static_cast<bool>(file_);
}

std::string FileSource::name() const { return pathUtf8(path_.filename()); }

size_t MemorySource::read(uint64_t offset, uint8_t* buffer, size_t n) {
	if (offset >= bytes_.size()) return 0;
	n = std::min<size_t>(n, bytes_.size() - static_cast<size_t>(offset));
	std::memcpy(buffer, bytes_.data() + offset, n);
	return n;
}

bool MemorySource::write(uint64_t offset, const uint8_t* data, size_t n) {
	if (offset + n > bytes_.size()) return false;
	std::memcpy(bytes_.data() + offset, data, n);
	return true;
}

bool readWholeFile(const std::filesystem::path& path, std::vector<uint8_t>& out, std::string& error) {
	std::ifstream in(path, std::ios::binary);
	if (!in) { error = "cannot open " + pathUtf8(path); return false; }
	in.seekg(0, std::ios::end);
	const std::streamoff size = in.tellg();
	in.seekg(0);
	out.resize(static_cast<size_t>(size));
	if (size > 0) in.read(reinterpret_cast<char*>(out.data()), size);
	if (!in) { error = "cannot read " + pathUtf8(path); return false; }
	return true;
}

bool writeWholeFile(const std::filesystem::path& path, const std::vector<uint8_t>& bytes, std::string& error) {
	std::ofstream out(path, std::ios::binary | std::ios::trunc);
	if (!out) { error = "cannot create " + pathUtf8(path); return false; }
	out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
	if (!out) { error = "cannot write " + pathUtf8(path); return false; }
	return true;
}

} // namespace hexlab
