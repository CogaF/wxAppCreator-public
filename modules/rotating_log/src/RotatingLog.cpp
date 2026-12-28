/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of SerialPortManager - see LICENSE.md.
 */

/*!
 * \file RotatingLog.cpp
 * \brief Implementation of RotatingLog.h.
 */

#include "RotatingLog.h"
#include "HexUtils.h"
#include "TimeUtils.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <system_error>

namespace SerialData {

namespace {
	std::filesystem::path pathOf(const std::string& utf8) {
		return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(utf8.data()), utf8.size()));
	}
	std::string utf8Of(const std::filesystem::path& p) {
		const std::u8string s = p.u8string();
		return std::string(s.begin(), s.end());
	}
	// "2026-10-14 10:59:10.769" -> "20261014", "105910"
	std::string stamp(uint64_t epochMs, bool day) {
		const std::string t = Utils::Time::toString(epochMs);
		if (t.size() < 19) return day ? "00000000" : "000000";
		return day ? t.substr(0, 4) + t.substr(5, 2) + t.substr(8, 2) : t.substr(11, 2) + t.substr(14, 2) + t.substr(17, 2);
	}
	// A file name part: what Windows allows.
	std::string safeName(std::string n) {
		for (char& c : n) if (std::string("<>:\"/\\|?*").find(c) != std::string::npos || static_cast<unsigned char>(c) < 32) c = '_';
		return n.empty() ? "port" : n;
	}
}

std::string toString(const RotatingLogOptions& o) {
	// The folder last: it may hold ';'.
	return "name=" + safeName(o.name) + ";mb=" + std::to_string(o.maxBytes >> 20) + ";daily=" + (o.daily ? "1" : "0")
		+ ";keep=" + std::to_string(o.keepFiles) + ";csv=" + (o.csv ? "1" : "0") + ";folder=" + o.folder;
}

std::optional<RotatingLogOptions> rotatingLogFromString(const std::string& text) {
	RotatingLogOptions o;
	const size_t folder = text.find(";folder=");
	if (folder == std::string::npos) return std::nullopt;
	o.folder = text.substr(folder + 8);
	std::string rest = text.substr(0, folder) + ";";
	size_t start = 0;
	while (start < rest.size()) {
		const size_t end = rest.find(';', start);
		const std::string item = rest.substr(start, end - start);
		start = end + 1;
		const size_t eq = item.find('=');
		if (eq == std::string::npos) continue;
		const std::string key = item.substr(0, eq), value = item.substr(eq + 1);
		const long n = std::strtol(value.c_str(), nullptr, 10);
		if (key == "name") o.name = safeName(value);
		else if (key == "mb") o.maxBytes = static_cast<uint64_t>(std::clamp(n, 0L, 100000L)) << 20;
		else if (key == "daily") o.daily = n != 0;
		else if (key == "keep") o.keepFiles = static_cast<int>(std::clamp(n, 0L, 100000L));
		else if (key == "csv") o.csv = n != 0;
	}
	if (o.folder.empty()) return std::nullopt;
	return o;
}

std::string RotatingLog::format(const LogRecord& r, bool csv) {
	std::string text;
	for (uint8_t b : r.bytes) text += (b >= 32 && b < 127 && !(csv && (b == '"' || b == ';'))) ? static_cast<char>(b) : '.';
	const std::string time = Utils::Time::toString(r.epochMs);
	if (csv) return time + ";" + r.direction + ";" + std::to_string(r.bytes.size()) + ";" + Utils::Hex::bytesToString(r.bytes) + ";\"" + text + "\";\"" + r.note + "\"\n";
	std::string line = time + "  " + r.direction + " (" + std::to_string(r.bytes.size()) + ")  " + Utils::Hex::bytesToString(r.bytes);
	if (!r.bytes.empty()) line += "  |" + text + "|";
	if (!r.note.empty()) line += "  " + r.note;
	return line + "\n";
}

bool RotatingLog::open(const RotatingLogOptions& options, uint64_t nowEpochMs, std::string& error) {
	close();
	options_ = options;
	options_.name = safeName(options_.name);
	folder_ = pathOf(options_.folder);
	std::error_code ec;
	std::filesystem::create_directories(folder_, ec);
	if (!std::filesystem::is_directory(folder_, ec)) { error = "cannot create the folder " + options_.folder; return false; }
	started_ = 0;
	if (!startFile(nowEpochMs)) { error = "cannot write in " + options_.folder; return false; }
	return true;
}

void RotatingLog::close() {
	if (file_.is_open()) file_.close();
	path_.clear();
	bytes_ = 0;
}

bool RotatingLog::startFile(uint64_t epochMs) {
	if (file_.is_open()) file_.close();
	day_ = stamp(epochMs, true);
	const std::string base = options_.name + "_" + day_ + "_" + stamp(epochMs, false);
	const std::string ext = options_.csv ? ".csv" : ".log";
	path_ = folder_ / pathOf(base + ext);
	for (int n = 2; std::filesystem::exists(path_) && n < 1000; ++n) path_ = folder_ / pathOf(base + "_" + std::to_string(n) + ext); // the same second
	file_.open(path_, std::ios::binary | std::ios::app);
	bytes_ = 0;
	if (!file_) return false;
	if (options_.csv) {
		const std::string head = "time;direction;bytes;hex;text;note\n";
		file_ << head;
		bytes_ += head.size();
	}
	++started_;
	prune();
	return true;
}

void RotatingLog::prune() {
	if (options_.keepFiles <= 0) return;
	// This log's files (name_YYYYMMDD_...), oldest first: the name sorts by time.
	std::vector<std::filesystem::path> files;
	std::error_code ec;
	const std::string prefix = options_.name + "_";
	for (const auto& entry : std::filesystem::directory_iterator(folder_, ec)) {
		if (!entry.is_regular_file(ec)) continue;
		const std::string name = utf8Of(entry.path().filename());
		const std::string ext = utf8Of(entry.path().extension());
		if (name.rfind(prefix, 0) == 0 && name.size() > prefix.size() + 8 && std::isdigit(static_cast<unsigned char>(name[prefix.size()])) && (ext == ".log" || ext == ".csv"))
			files.push_back(entry.path());
	}
	std::sort(files.begin(), files.end());
	while (files.size() > static_cast<size_t>(options_.keepFiles)) {
		if (files.front() != path_) std::filesystem::remove(files.front(), ec);
		files.erase(files.begin());
	}
}

bool RotatingLog::write(const LogRecord& record) {
	if (!file_.is_open()) return false;
	const std::string line = format(record, options_.csv);
	const bool newDay = options_.daily && stamp(record.epochMs, true) != day_;
	const bool full = options_.maxBytes > 0 && bytes_ > 0 && bytes_ + line.size() > options_.maxBytes;
	if ((newDay || full) && !startFile(record.epochMs)) return false;
	file_ << line;
	file_.flush(); // a crash or a power cut loses nothing written
	bytes_ += line.size();
	return static_cast<bool>(file_);
}

}
