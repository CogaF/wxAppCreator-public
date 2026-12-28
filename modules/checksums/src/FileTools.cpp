/*
 * Copyright (C) 2026 Coga Fation
 * SPDX-License-Identifier: LicenseRef-Proprietary-CogaFation
 * This file is part of wxHexLab - see LICENSE.md.
 */

/*!
 * \file FileTools.cpp
 * \brief Implementation of FileTools.h.
 */

#include "FileTools.h"
#include "Platform.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstdio>
#include <fstream>
#include <random>
#include <system_error>

namespace hexlab {

namespace {
	constexpr size_t kChunk = 1 << 20;

	std::string partSuffix(size_t index) {
		char buf[16];
		std::snprintf(buf, sizeof buf, ".%03zu", index);
		return buf;
	}
}

CompareResult compare(const Document& a, const Document& b, size_t maxRanges, const Progress& progress) {
	CompareResult r;
	r.sizeA = a.size();
	r.sizeB = b.size();
	const uint64_t common = std::min(r.sizeA, r.sizeB);
	std::vector<uint8_t> bufA(kChunk), bufB(kChunk);
	bool inRun = false;
	for (uint64_t pos = 0; pos < common;) {
		const size_t n = static_cast<size_t>(std::min<uint64_t>(kChunk, common - pos));
		a.read(pos, bufA.data(), n);
		b.read(pos, bufB.data(), n);
		for (size_t i = 0; i < n; ++i) {
			if (bufA[i] != bufB[i]) {
				++r.differentBytes;
				if (inRun) {
					if (!r.truncated) r.differences.back().length++;
				} else {
					inRun = true;
					if (r.differences.size() < maxRanges) r.differences.push_back(Range{ pos + i, 1 });
					else r.truncated = true;
				}
			} else {
				inRun = false;
			}
		}
		pos += n;
		if (progress && !progress(pos, common)) { r.cancelled = true; break; }
	}
	return r;
}

std::vector<std::filesystem::path> splitFile(const std::filesystem::path& file, uint64_t partSize, const std::filesystem::path& outputDir, std::string& error, const Progress& progress) {
	std::vector<std::filesystem::path> parts;
	if (partSize == 0) { error = "the part size must be at least 1 byte"; return {}; }
	std::ifstream in(file, std::ios::binary);
	if (!in) { error = "cannot open " + pathUtf8(file); return {}; }
	std::error_code ec;
	const uint64_t total = std::filesystem::file_size(file, ec);
	if (ec) { error = ec.message(); return {}; }
	if (total / partSize >= 999) { error = "more than 999 parts: choose a larger part size"; return {}; }
	std::vector<char> buffer(kChunk);
	uint64_t done = 0;
	for (size_t index = 1; done < total || index == 1; ++index) {
		const std::filesystem::path part = outputDir / (pathUtf8(file.filename()) + partSuffix(index));
		std::ofstream out(part, std::ios::binary | std::ios::trunc);
		if (!out) { error = "cannot create " + pathUtf8(part); return {}; }
		parts.push_back(part);
		for (uint64_t inPart = 0; inPart < partSize && done < total;) {
			const auto n = static_cast<std::streamsize>(std::min<uint64_t>({ kChunk, partSize - inPart, total - done }));
			in.read(buffer.data(), n);
			if (in.gcount() != n) { error = "read error"; return {}; }
			out.write(buffer.data(), n);
			if (!out) { error = "cannot write " + pathUtf8(part); return {}; }
			inPart += static_cast<uint64_t>(n);
			done += static_cast<uint64_t>(n);
			if (progress && !progress(done, total)) { error = "cancelled"; return {}; }
		}
		if (total == 0) break;
	}
	return parts;
}

std::vector<std::filesystem::path> findSplitParts(const std::filesystem::path& firstPart) {
	std::vector<std::filesystem::path> parts;
	const std::string name = pathUtf8(firstPart.filename());
	if (name.size() < 5 || name.compare(name.size() - 4, 4, ".001") != 0) return { firstPart };
	const std::string base = name.substr(0, name.size() - 4);
	for (size_t i = 1; i < 1000; ++i) {
		const std::filesystem::path p = firstPart.parent_path() / utf8Path(base + partSuffix(i));
		std::error_code ec;
		if (!std::filesystem::is_regular_file(p, ec)) break;
		parts.push_back(p);
	}
	return parts;
}

bool joinFiles(const std::vector<std::filesystem::path>& parts, const std::filesystem::path& output, std::string& error, const Progress& progress) {
	if (parts.empty()) { error = "no parts"; return false; }
	uint64_t total = 0, done = 0;
	for (const auto& p : parts) {
		std::error_code ec;
		total += std::filesystem::file_size(p, ec);
		if (ec) { error = pathUtf8(p) + ": " + ec.message(); return false; }
	}
	std::ofstream out(output, std::ios::binary | std::ios::trunc);
	if (!out) { error = "cannot create " + pathUtf8(output); return false; }
	std::vector<char> buffer(kChunk);
	for (const auto& p : parts) {
		std::ifstream in(p, std::ios::binary);
		if (!in) { error = "cannot open " + pathUtf8(p); return false; }
		while (in) {
			in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
			const std::streamsize n = in.gcount();
			if (n <= 0) break;
			out.write(buffer.data(), n);
			if (!out) { error = "cannot write " + pathUtf8(output); return false; }
			done += static_cast<uint64_t>(n);
			if (progress && !progress(done, total)) { error = "cancelled"; return false; }
		}
	}
	return true;
}

const char* shredMethodName(ShredMethod m) {
	switch (m) {
	case ShredMethod::Zeros: return "1 pass: zeros (fast)";
	case ShredMethod::Random: return "1 pass: random";
	case ShredMethod::Nist80088: return "NIST SP 800-88 Clear (1 pass)";
	case ShredMethod::Dod3: return "US DoD 5220.22-M (3 passes)";
	case ShredMethod::Dod7: return "US DoD 5220.22-M ECE (7 passes)";
	case ShredMethod::BsiVsitr: return "German BSI VSITR (7 passes)";
	case ShredMethod::Gutmann: return "Gutmann (35 passes, slow)";
	default: return "?";
	}
}

namespace {

	/*! \brief Why a file cannot be opened for writing, in words. */
	std::string whyNotWritable(const std::filesystem::path& file) {
		std::error_code ec;
		const auto st = std::filesystem::status(file, ec);
		if (ec || !std::filesystem::exists(st)) return "the file no longer exists";
		using std::filesystem::perms;
		if ((st.permissions() & (perms::owner_write | perms::group_write | perms::others_write)) == perms::none)
			return "read-only file";
		return "cannot open for writing (locked or in use by another program, or no permission)";
	}
}

std::vector<ShredPass> shredPasses(ShredMethod m) {
	const ShredPass random;
	switch (m) {
	case ShredMethod::Zeros: case ShredMethod::Nist80088: return { { 0x00 } };
	case ShredMethod::Random: return { random };
	case ShredMethod::Dod3: return { { 0x00 }, { 0xFF }, random };
	case ShredMethod::Dod7: return { { 0x00 }, { 0xFF }, random, random, { 0x00 }, { 0xFF }, random };
	case ShredMethod::BsiVsitr: return { { 0x00 }, { 0xFF }, { 0x00 }, { 0xFF }, { 0x00 }, { 0xFF }, { 0xAA } };
	case ShredMethod::Gutmann: {
		std::vector<ShredPass> p(4, random);
		const std::vector<ShredPass> fixed = {
			{ 0x55 }, { 0xAA }, { 0x92, 0x49, 0x24 }, { 0x49, 0x24, 0x92 }, { 0x24, 0x92, 0x49 },
			{ 0x00 }, { 0x11 }, { 0x22 }, { 0x33 }, { 0x44 }, { 0x55 }, { 0x66 }, { 0x77 }, { 0x88 }, { 0x99 },
			{ 0xAA }, { 0xBB }, { 0xCC }, { 0xDD }, { 0xEE }, { 0xFF },
			{ 0x92, 0x49, 0x24 }, { 0x49, 0x24, 0x92 }, { 0x24, 0x92, 0x49 },
			{ 0x6D, 0xB6, 0xDB }, { 0xB6, 0xDB, 0x6D }, { 0xDB, 0x6D, 0xB6 } };
		p.insert(p.end(), fixed.begin(), fixed.end());
		p.insert(p.end(), 4, random);
		return p;
	}
	default: return { { 0x00 } };
	}
}

std::string shredPassLabel(const ShredPass& pass) {
	if (pass.empty()) return "random";
	static const char* const h = "0123456789ABCDEF";
	std::string s;
	for (uint8_t b : pass) { if (!s.empty()) s += ' '; s += h[b >> 4]; s += h[b & 0x0F]; }
	return s;
}

std::string shredPassesToString(const std::vector<ShredPass>& passes) {
	static const char* const h = "0123456789ABCDEF";
	std::string s;
	for (const ShredPass& p : passes) {
		if (!s.empty()) s += ';';
		if (p.empty()) { s += 'R'; continue; }
		for (uint8_t b : p) { s += h[b >> 4]; s += h[b & 0x0F]; }
	}
	return s;
}

std::vector<ShredPass> shredPassesFromString(const std::string& text) {
	std::vector<ShredPass> out;
	size_t i = 0;
	while (true) {
		const size_t j = text.find(';', i);
		std::string tok = text.substr(i, j == std::string::npos ? std::string::npos : j - i);
		std::string hex;
		for (char c : tok) if (c != ' ' && c != '\t') hex += c;
		if (hex == "R" || hex == "r") {
			out.push_back({});
		} else if (!hex.empty() && hex.size() % 2 == 0 &&
		           hex.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos) {
			auto val = [](char c) -> int { return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10; };
			ShredPass p;
			for (size_t k = 0; k + 1 < hex.size(); k += 2) p.push_back(static_cast<uint8_t>(val(hex[k]) * 16 + val(hex[k + 1])));
			out.push_back(std::move(p));
		}
		// else: blank or malformed token - skipped
		if (j == std::string::npos) break;
		i = j + 1;
	}
	return out;
}

size_t shredPassCount(ShredMethod m) { return shredPasses(m).size(); }

bool shredFile(const std::filesystem::path& file, ShredMethod method, std::string& error, const Progress& progress) {
	return shredFile(file, shredPasses(method), error, progress);
}

bool shredFile(const std::filesystem::path& file, const std::vector<ShredPass>& passes, std::string& error, const Progress& progress) {
	if (passes.empty()) { error = "no overwrite passes defined"; return false; }
	std::error_code ec;
	if (!std::filesystem::is_regular_file(file, ec)) { error = "not a regular file: " + pathUtf8(file); return false; }
	const uint64_t size = std::filesystem::file_size(file, ec);
	if (ec) { error = ec.message(); return false; }
	std::random_device seed;
	std::mt19937_64 rng((static_cast<uint64_t>(seed()) << 32) ^ seed());
	std::vector<char> buffer(kChunk);
	const uint64_t total = size * passes.size();
	uint64_t done = 0;
	for (const ShredPass& pass : passes) {
		std::fstream f(file, std::ios::in | std::ios::out | std::ios::binary);
		if (!f) { error = whyNotWritable(file); return false; }
		for (uint64_t pos = 0; pos < size;) {
			const size_t n = static_cast<size_t>(std::min<uint64_t>(kChunk, size - pos));
			if (pass.empty()) {
				for (size_t i = 0; i < n; i += 8) {
					const uint64_t r = rng();
					for (size_t k = 0; k < 8 && i + k < n; ++k) buffer[i + k] = static_cast<char>(r >> (8 * k));
				}
			} else {
				// Patterns of 3 bytes are repeated from the file start, also across chunks.
				for (size_t i = 0; i < n; ++i) buffer[i] = static_cast<char>(pass[(pos + i) % pass.size()]);
			}
			f.write(buffer.data(), static_cast<std::streamsize>(n));
			if (!f) { error = "write error (disk full or device removed?)"; return false; }
			pos += n;
			done += n;
			if (progress && !progress(done, total)) { error = "cancelled - the file is partly overwritten"; return false; }
		}
		f.close();
		Platform::flushFileToDisk(file);
	}
	// Rename to a random name of the same length (the old name may stay in the directory otherwise).
	std::string randomName;
	const std::string chars = "abcdefghijklmnopqrstuvwxyz0123456789";
	for (size_t i = 0; i < std::max<size_t>(8, pathUtf8(file.filename()).size()); ++i) randomName += chars[rng() % chars.size()];
	std::filesystem::path target = file.parent_path() / randomName;
	std::filesystem::rename(file, target, ec);
	if (ec) target = file;
	std::filesystem::resize_file(target, 0, ec);
	std::filesystem::remove(target, ec);
	if (ec) { error = "overwritten, but cannot delete: " + ec.message(); return false; }
	return true;
}

// --- Folders ---------------------------------------------------------------------------------

bool isRiskyExtension(const std::filesystem::path& file) {
	static const char* const kRisky[] = {
		// Windows programs, drivers, libraries, system and boot files
		".exe", ".dll", ".sys", ".drv", ".ocx", ".cpl", ".scr", ".msi", ".msp", ".mui", ".cat", ".inf",
		".efi", ".com", ".bat", ".cmd", ".ps1", ".vbs", ".reg", ".ini", ".lnk", ".manifest", ".dat",
		// Linux / Unix libraries, modules, boot and configuration files
		".so", ".ko", ".a", ".o", ".sh", ".service", ".conf", ".cfg", ".img", ".initrd", ".mod",
		// Disk images, databases, virtual machines
		".iso", ".vhd", ".vhdx", ".vmdk", ".qcow2", ".db", ".sqlite" };
	std::string ext = pathUtf8(file.extension());
	for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	// "libfoo.so.1.2": a versioned shared library
	if (pathUtf8(file.filename()).find(".so.") != std::string::npos) return true;
	for (const char* r : kRisky) if (ext == r) return true;
	return false;
}

std::string protectedFolderReason(const std::filesystem::path& folder) {
	std::error_code ec;
	std::filesystem::path p = std::filesystem::weakly_canonical(folder, ec);
	if (ec || p.empty()) p = std::filesystem::absolute(folder, ec);
	if (p.empty() || !p.has_relative_path() || p == p.root_path()) return "the root of a drive";
	auto lower = [](std::string s) {
		for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		for (char& c : s) if (c == '\\') c = '/';
		while (s.size() > 1 && s.back() == '/') s.pop_back();
		return s;
	};
	const std::string path = lower(pathUtf8(p));
	auto inside = [&](const std::string& base) { return path == base || path.rfind(base + "/", 0) == 0; };
	// Home folder itself is refused; below it everything is the user's own (even when the home is
	// inside a system folder, like /root for the root user).
	for (const char* var : { "HOME", "USERPROFILE" }) {
		if (const char* home = std::getenv(var)) {
			const std::string h = lower(home);
			if (h.size() <= 1) continue;
			if (path == h) return "your home folder itself";
			if (path.rfind(h + "/", 0) == 0) return {};
		}
	}
	// System folders: Windows ones after the drive letter, Unix ones from the root.
	const std::string drive = p.has_root_name() ? lower(pathUtf8(p.root_name())) : std::string();
	static const char* const kWindows[] = { "/windows", "/program files", "/program files (x86)", "/programdata",
		"/system volume information", "/recovery", "/boot", "/$recycle.bin" };
	static const char* const kUnix[] = { "/bin", "/boot", "/dev", "/etc", "/lib", "/lib32", "/lib64", "/libx32", "/proc",
		"/root", "/run", "/sbin", "/snap", "/sys", "/usr", "/var", "/opt", "/srv", "/efi" };
	for (const char* w : kWindows) if (!drive.empty() && inside(drive + w)) return "a system folder (" + std::string(w + 1) + ")";
	for (const char* u : kUnix) if (drive.empty() && inside(u)) return "a system folder (" + std::string(u) + ")";
	return {};
}

std::vector<FolderEntry> listFolder(const std::filesystem::path& folder, std::string& error) {
	std::vector<FolderEntry> files;
	std::error_code ec;
	if (!std::filesystem::is_directory(folder, ec)) { error = "not a folder: " + pathUtf8(folder); return files; }
	std::filesystem::recursive_directory_iterator it(folder, std::filesystem::directory_options::skip_permission_denied, ec), end;
	if (ec) { error = ec.message(); return files; }
	for (; it != end; it.increment(ec)) {
		if (ec) { error = ec.message(); ec.clear(); continue; }
		const auto st = it->symlink_status(ec);
		if (ec) continue;
		if (std::filesystem::is_symlink(st) || std::filesystem::is_regular_file(st)) {
			FolderEntry e;
			e.path = it->path();
			e.size = std::filesystem::is_regular_file(st) ? it->file_size(ec) : 0;
			e.risky = isRiskyExtension(e.path);
			files.push_back(std::move(e));
		}
	}
	return files;
}

std::vector<ShredResult> shredFolder(const std::filesystem::path& folder, const std::vector<FolderEntry>& files, ShredMethod method, const Progress& progress) {
	return shredFolder(folder, files, shredPasses(method), progress);
}

std::vector<ShredResult> shredFolder(const std::filesystem::path& folder, const std::vector<FolderEntry>& files, const std::vector<ShredPass>& passes, const Progress& progress) {
	std::vector<ShredResult> results;
	uint64_t total = 0, done = 0;
	const uint64_t passCount = passes.empty() ? 1 : passes.size();
	for (const auto& f : files) total += f.size * passCount + 1; // +1: every file counts, also the empty ones
	bool cancelled = false;
	for (const auto& f : files) {
		ShredResult r;
		r.path = f.path;
		std::error_code ec;
		if (cancelled) {
			r.error = "not processed (cancelled)";
		} else if (std::filesystem::is_symlink(std::filesystem::symlink_status(f.path, ec))) {
			// A link is removed, its target is never touched.
			r.ok = std::filesystem::remove(f.path, ec);
			if (!r.ok) r.error = ec ? ec.message() : "cannot delete the link";
		} else {
			const uint64_t base = done;
			r.ok = shredFile(f.path, passes, r.error, [&](uint64_t d, uint64_t) {
				return !progress || progress(base + d, total);
			});
			if (r.error == "cancelled - the file is partly overwritten") cancelled = true;
		}
		done += f.size * passCount + 1;
		if (!cancelled && progress && !progress(done, total)) cancelled = true;
		results.push_back(std::move(r));
	}
	// Remove the folders left empty, deepest first, then the folder itself.
	std::vector<std::filesystem::path> dirs;
	std::error_code ec;
	for (std::filesystem::recursive_directory_iterator it(folder, std::filesystem::directory_options::skip_permission_denied, ec), end; it != end; it.increment(ec)) {
		if (ec) break;
		if (it->is_directory(ec) && !it->is_symlink(ec)) dirs.push_back(it->path());
	}
	std::sort(dirs.begin(), dirs.end(), [](const auto& a, const auto& b) { return pathUtf8(a).size() > pathUtf8(b).size(); });
	for (const auto& d : dirs) std::filesystem::remove(d, ec); // only succeeds when empty
	std::filesystem::remove(folder, ec);
	return results;
}

} // namespace hexlab
