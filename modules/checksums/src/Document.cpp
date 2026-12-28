/*
 * Copyright (C) 2026 Coga Fation
 * SPDX-License-Identifier: LicenseRef-Proprietary-CogaFation
 * This file is part of wxHexLab - see LICENSE.md.
 */

/*!
 * \file Document.cpp
 * \brief Implementation of Document.h.
 */

#include "Document.h"

#include <algorithm>
#include <cstring>
#include <system_error>

namespace hexlab {

namespace {
	constexpr size_t kChunk = 1 << 20; // 1 MiB per read/write when copying
}

Document::Document(std::unique_ptr<ByteSource> source) : source_(std::move(source)) {
	if (!source_) source_ = std::make_unique<MemorySource>();
	resetToSource();
}

void Document::resetToSource() {
	pieces_.clear();
	addBuffer_.clear();
	addBuffer_.shrink_to_fit();
	if (source_->size() > 0) pieces_.push_back(Piece{ false, 0, source_->size() });
	rebuildStarts(0);
	clearHistory();
	stateId_ = savedStateId_ = 0;
}

void Document::rebuildStarts(size_t fromIndex) {
	starts_.resize(pieces_.size());
	for (size_t i = fromIndex; i < pieces_.size(); ++i)
		starts_[i] = i ? starts_[i - 1] + pieces_[i - 1].length : 0;
	size_ = pieces_.empty() ? 0 : starts_.back() + pieces_.back().length;
}

size_t Document::pieceIndex(uint64_t offset) const {
	if (offset >= size_) return pieces_.size();
	const auto it = std::upper_bound(starts_.begin(), starts_.end(), offset);
	return static_cast<size_t>(it - starts_.begin()) - 1;
}

size_t Document::read(uint64_t offset, uint8_t* buffer, size_t n) const {
	if (offset >= size_ || n == 0) return 0;
	n = static_cast<size_t>(std::min<uint64_t>(n, size_ - offset));
	size_t done = 0;
	for (size_t i = pieceIndex(offset); i < pieces_.size() && done < n; ++i) {
		const Piece& p = pieces_[i];
		const uint64_t inPiece = offset + done - starts_[i];
		const size_t take = static_cast<size_t>(std::min<uint64_t>(p.length - inPiece, n - done));
		if (p.add) {
			std::memcpy(buffer + done, addBuffer_.data() + p.start + inPiece, take);
		} else {
			const size_t got = source_->read(p.start + inPiece, buffer + done, take);
			if (got < take) std::memset(buffer + done + got, 0, take - got); // unreadable: shown as 00
		}
		done += take;
	}
	return done;
}

std::vector<uint8_t> Document::read(uint64_t offset, size_t n) const {
	std::vector<uint8_t> out(static_cast<size_t>(std::min<uint64_t>(n, offset < size_ ? size_ - offset : 0)));
	out.resize(read(offset, out.data(), out.size()));
	return out;
}

uint8_t Document::at(uint64_t offset) const {
	uint8_t b = 0;
	read(offset, &b, 1);
	return b;
}

bool Document::isChanged(uint64_t offset) const {
	const size_t i = pieceIndex(offset);
	return i < pieces_.size() && pieces_[i].add;
}

bool Document::readable(uint64_t offset) const {
	if (offset >= size_) return false;
	const size_t i = pieceIndex(offset);
	if (i >= pieces_.size()) return false;
	const Piece& p = pieces_[i];
	if (p.add) return true; // edited bytes are always readable
	return source_->readable(p.start + (offset - starts_[i]));
}

void Document::apply(size_t index, size_t removeCount, const std::vector<Piece>& insert) {
	pieces_.erase(pieces_.begin() + static_cast<std::ptrdiff_t>(index), pieces_.begin() + static_cast<std::ptrdiff_t>(index + removeCount));
	pieces_.insert(pieces_.begin() + static_cast<std::ptrdiff_t>(index), insert.begin(), insert.end());
	rebuildStarts(index);
}

bool Document::edit(uint64_t offset, uint64_t removeLength, const uint8_t* data, size_t n) {
	if (readOnly_ || offset > size_ || removeLength > size_ - offset) return false;
	if (removeLength != n && !canResize()) return false;
	if (removeLength == 0 && n == 0) return true;

	Piece added{ true, addBuffer_.size(), n };
	if (n) addBuffer_.insert(addBuffer_.end(), data, data + n);

	const uint64_t endOffset = offset + removeLength;
	size_t first = pieceIndex(offset);
	size_t last = pieceIndex(endOffset); // one past the last piece touched
	if (last < pieces_.size() && starts_[last] < endOffset) ++last;
	if (first < pieces_.size() && starts_[first] < offset && last <= first) last = first + 1; // insert inside a piece

	std::vector<Piece> replacement;
	if (first < pieces_.size() && starts_[first] < offset)
		replacement.push_back(Piece{ pieces_[first].add, pieces_[first].start, offset - starts_[first] });
	if (n) replacement.push_back(added);
	if (last > first) {
		const Piece& p = pieces_[last - 1];
		const uint64_t pieceEnd = starts_[last - 1] + p.length;
		if (endOffset < pieceEnd) {
			const uint64_t cut = endOffset - starts_[last - 1];
			replacement.push_back(Piece{ p.add, p.start + cut, p.length - cut });
		}
	}
	// Typing goes on at the end of the previous add piece: grow it instead of adding pieces.
	if (first > 0 && (first >= pieces_.size() || starts_[first] == offset) && !replacement.empty()) {
		const Piece& left = pieces_[first - 1];
		const Piece& right = replacement.front();
		if (left.add && right.add && left.start + left.length == right.start) {
			--first;
			replacement.front() = Piece{ true, left.start, left.length + right.length };
		}
	}
	// Merge neighbours inside the replacement (left part + new bytes typed at its end).
	std::vector<Piece> merged;
	for (const Piece& p : replacement) {
		if (p.length == 0) continue;
		if (!merged.empty() && merged.back().add == p.add && merged.back().start + merged.back().length == p.start)
			merged.back().length += p.length;
		else
			merged.push_back(p);
	}

	Change change;
	change.index = first;
	change.removed.assign(pieces_.begin() + static_cast<std::ptrdiff_t>(first), pieces_.begin() + static_cast<std::ptrdiff_t>(last));
	change.added = merged;
	change.shown = Range{ offset, n };
	apply(first, last - first, merged);

	if (groupDepth_ > 0 && groupOpen_ && !undo_.empty()) {
		undo_.back().changes.push_back(std::move(change));
	} else {
		Step step;
		step.id = nextId_++;
		step.changes.push_back(std::move(change));
		undo_.push_back(std::move(step));
		if (groupDepth_ > 0) groupOpen_ = true;
	}
	redo_.clear();
	stateId_ = undo_.back().id;
	return true;
}

bool Document::insert(uint64_t offset, const uint8_t* data, size_t n) {
	return n == 0 || edit(offset, 0, data, n);
}

bool Document::overwrite(uint64_t offset, const uint8_t* data, size_t n) {
	if (offset > size_) return false;
	const uint64_t inside = std::min<uint64_t>(n, size_ - offset);
	if (inside < n && !canResize()) return false;
	return n == 0 || edit(offset, inside, data, n);
}

bool Document::erase(uint64_t offset, uint64_t length) {
	return length == 0 || edit(offset, length, nullptr, 0);
}

bool Document::replace(uint64_t offset, uint64_t length, const uint8_t* data, size_t n) {
	return edit(offset, length, data, n);
}

void Document::beginGroup() {
	if (groupDepth_++ == 0) groupOpen_ = false;
}

void Document::endGroup() {
	if (groupDepth_ > 0 && --groupDepth_ == 0) groupOpen_ = false;
}

bool Document::undo(Range* changed) {
	if (undo_.empty() || readOnly_) return false;
	Step step = std::move(undo_.back());
	undo_.pop_back();
	for (auto it = step.changes.rbegin(); it != step.changes.rend(); ++it)
		apply(it->index, it->added.size(), it->removed);
	if (changed && !step.changes.empty()) *changed = Range{ step.changes.front().shown.offset, 0 };
	redo_.push_back(std::move(step));
	stateId_ = undo_.empty() ? 0 : undo_.back().id;
	return true;
}

bool Document::redo(Range* changed) {
	if (redo_.empty() || readOnly_) return false;
	Step step = std::move(redo_.back());
	redo_.pop_back();
	for (const Change& c : step.changes) apply(c.index, c.removed.size(), c.added);
	if (changed && !step.changes.empty()) *changed = step.changes.back().shown;
	stateId_ = step.id;
	undo_.push_back(std::move(step));
	return true;
}

void Document::clearHistory() {
	undo_.clear();
	redo_.clear();
	groupDepth_ = 0;
	groupOpen_ = false;
}

bool Document::writeAll(std::ostream& out, Range range, const Progress& progress, std::string& error) const {
	std::vector<uint8_t> buffer(kChunk);
	for (uint64_t done = 0; done < range.length;) {
		const size_t n = static_cast<size_t>(std::min<uint64_t>(kChunk, range.length - done));
		const size_t got = read(range.offset + done, buffer.data(), n);
		out.write(reinterpret_cast<const char*>(buffer.data()), static_cast<std::streamsize>(got));
		if (!out) { error = "write error"; return false; }
		done += got;
		if (got < n) { error = "read error"; return false; }
		if (progress && !progress(done, range.length)) { error = "cancelled"; return false; }
	}
	return true;
}

bool Document::writeTo(const std::filesystem::path& path, Range range, std::string& error, const Progress& progress) const {
	if (range.length == 0 && range.offset == 0) range.length = size_;
	if (range.offset > size_) range = Range{ size_, 0 };
	range.length = std::min(range.length, size_ - range.offset);
	std::ofstream out(path, std::ios::binary | std::ios::trunc);
	if (!out) { error = "cannot create " + pathUtf8(path); return false; }
	if (!writeAll(out, range, progress, error)) return false;
	out.close();
	if (!out) { error = "cannot write " + pathUtf8(path); return false; }
	return true;
}

bool Document::save(std::string& error, const Progress& progress) {
	if (readOnly_) { error = "the document is read-only"; return false; }
	if (!modified()) return true;

	// In place: the original bytes are all still at their own offsets, only add pieces to write.
	bool inPlace = source_->writable() && size_ == source_->size();
	for (size_t i = 0; inPlace && i < pieces_.size(); ++i)
		if (!pieces_[i].add && pieces_[i].start != starts_[i]) inPlace = false;
	if (inPlace) {
		uint64_t total = 0, done = 0;
		for (const Piece& p : pieces_) if (p.add) total += p.length;
		for (size_t i = 0; i < pieces_.size(); ++i) {
			const Piece& p = pieces_[i];
			if (!p.add) continue;
			if (!source_->write(starts_[i], addBuffer_.data() + p.start, static_cast<size_t>(p.length))) {
				error = "cannot write at offset " + std::to_string(starts_[i]);
				return false;
			}
			done += p.length;
			if (progress) progress(done, total);
		}
		if (!source_->flush()) { error = "cannot flush the changes"; return false; }
		resetToSource();
		return true;
	}

	if (!source_->resizable()) { error = "the size of this source cannot change"; return false; }
	auto* file = dynamic_cast<FileSource*>(source_.get());
	if (!file) { error = "no file yet: use Save As"; return false; }
	if (!file->writable()) { error = "the file is read-only"; return false; }

	const std::filesystem::path target = file->path();
	std::filesystem::path temp = target;
	temp += ".hexlab-tmp";
	if (!writeTo(temp, Range{ 0, size_ }, error, progress)) {
		std::error_code ignored;
		std::filesystem::remove(temp, ignored);
		return false;
	}
	file->close();
	std::error_code ec;
	std::filesystem::rename(temp, target, ec);
	if (ec) {
		error = "cannot replace " + pathUtf8(target) + ": " + ec.message() + " (the new content is in " + pathUtf8(temp) + ")";
		file->reopen();
		return false;
	}
	if (!file->reopen()) { error = file->error(); return false; }
	resetToSource();
	return true;
}

bool Document::saveAs(const std::filesystem::path& path, std::string& error, const Progress& progress) {
	std::error_code ec;
	if (!source_->path().empty() && std::filesystem::equivalent(path, source_->path(), ec)) return save(error, progress);
	if (!writeTo(path, Range{ 0, size_ }, error, progress)) return false;
	auto file = std::make_unique<FileSource>(path);
	if (!file->isOpen()) { error = file->error(); return false; }
	source_ = std::move(file);
	fixedSize_ = false;
	resetToSource();
	return true;
}

} // namespace hexlab
