/*
 * Copyright (C) 2026 Coga Fation
 * SPDX-License-Identifier: LicenseRef-Proprietary-CogaFation
 * This file is part of wxHexLab - see LICENSE.md.
 */

#pragma once

#include "ByteSource.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

/*!
 * \file Document.h
 * \brief An editable view of a ByteSource that never loads it: a piece table.
 *
 * The document is a list of pieces, each one a range of the ORIGINAL source or of the ADD buffer
 * (the bytes typed or pasted, append-only). Insert, overwrite and delete only split and replace
 * pieces, so editing a 100 GB file costs the same as editing a small one, and the original stays
 * untouched until save().
 *
 * Undo / redo: every edit replaces a run of pieces by another run; the step keeps both runs, so
 * undoing and redoing is exact and history is unlimited (memory: a few pieces per edit). Edits
 * between beginGroup() and endGroup() undo as one step (replace all, paste over a selection).
 *
 * save() writes only the changed bytes in place when the layout is unchanged (overwrite only, the
 * normal case for disks and processes); otherwise it writes a new file next to the original and
 * replaces it. History is cleared after a save, because the original bytes the pieces point to
 * have changed.
 */
namespace hexlab {

/*! \brief A range [offset, offset + length). */
struct Range {
	uint64_t offset = 0; /*!< first byte */
	uint64_t length = 0; /*!< number of bytes */
	uint64_t end() const { return offset + length; }
	bool contains(uint64_t o) const { return o >= offset && o < offset + length; }
};

/*! \brief See the file comment. */
class Document {
public:
	/*! \brief A document over source (nullptr: an empty, new document). */
	explicit Document(std::unique_ptr<ByteSource> source = nullptr);

	/*! \brief Current size in bytes. */
	uint64_t size() const { return size_; }
	/*! \brief Reads up to n bytes at offset; returns the number read. */
	size_t read(uint64_t offset, uint8_t* buffer, size_t n) const;
	/*! \brief Reads up to n bytes at offset. */
	std::vector<uint8_t> read(uint64_t offset, size_t n) const;
	/*! \brief The byte at offset (0 past the end). */
	uint8_t at(uint64_t offset) const;

	/*! \brief Inserts n bytes at offset (0 ... size()). */
	bool insert(uint64_t offset, const uint8_t* data, size_t n);
	/*! \brief Overwrites n bytes at offset; bytes past the end extend the document (if resizable). */
	bool overwrite(uint64_t offset, const uint8_t* data, size_t n);
	/*! \brief Deletes length bytes at offset. */
	bool erase(uint64_t offset, uint64_t length);
	/*! \brief Replaces length bytes at offset by n new bytes. */
	bool replace(uint64_t offset, uint64_t length, const uint8_t* data, size_t n);
	/*! \brief Convenience overloads. */
	bool insert(uint64_t offset, const std::vector<uint8_t>& d) { return insert(offset, d.data(), d.size()); }
	bool overwrite(uint64_t offset, const std::vector<uint8_t>& d) { return overwrite(offset, d.data(), d.size()); }

	/*! \brief True if size changes (insert, delete, typing past the end) are allowed. */
	bool canResize() const { return !fixedSize_ && !readOnly_; }
	/*! \brief Forbids size changes (disks, processes) - overwrite only. */
	void setFixedSize(bool fixed) { fixedSize_ = fixed; }
	bool fixedSize() const { return fixedSize_; }
	/*! \brief Forbids every change. */
	void setReadOnly(bool ro) { readOnly_ = ro; }
	bool readOnly() const { return readOnly_; }

	/*! \brief Starts a group: the edits until endGroup() undo as one step. Groups nest. */
	void beginGroup();
	/*! \brief Ends a group. */
	void endGroup();

	bool canUndo() const { return !undo_.empty(); }
	bool canRedo() const { return !redo_.empty(); }
	/*! \brief Undoes one step; changed receives the range to show (the first edit of the step). */
	bool undo(Range* changed = nullptr);
	/*! \brief Redoes one step. */
	bool redo(Range* changed = nullptr);
	/*! \brief Forgets the history (keeps the content). */
	void clearHistory();
	/*! \brief Number of steps that can be undone. */
	size_t undoCount() const { return undo_.size(); }

	/*! \brief True if the content differs from the last save (or open). */
	bool modified() const { return stateId_ != savedStateId_; }
	/*! \brief True if the byte at offset was typed/pasted (not from the original source). */
	bool isChanged(uint64_t offset) const;
	/*! \brief True if the byte at offset is readable (edited bytes always are; else asks the source). */
	bool readable(uint64_t offset) const;

	/*! \brief Writes the changes to the source (see the file comment). */
	bool save(std::string& error, const Progress& progress = {});
	/*! \brief Writes the whole content to path and continues editing that file. */
	bool saveAs(const std::filesystem::path& path, std::string& error, const Progress& progress = {});
	/*! \brief Writes [range] (or everything if range.length == 0 and wholeIfEmpty) to path; the document is unchanged. */
	bool writeTo(const std::filesystem::path& path, Range range, std::string& error, const Progress& progress = {}) const;

	/*! \brief The source (never null: a new document has an empty MemorySource). */
	ByteSource& source() { return *source_; }
	const ByteSource& source() const { return *source_; }
	/*! \brief Name for the tab and title bar. */
	std::string name() const { return source_->name(); }
	/*! \brief Number of pieces (diagnostics, tests). */
	size_t pieceCount() const { return pieces_.size(); }

private:
	struct Piece {
		bool add = false;   // false: original source, true: add buffer
		uint64_t start = 0; // offset inside the source / add buffer
		uint64_t length = 0;
	};
	struct Change {
		size_t index = 0;            // first piece replaced
		std::vector<Piece> removed;  // pieces before the change
		std::vector<Piece> added;    // pieces after the change
		Range shown;                 // what to show after undo / redo
	};
	struct Step {
		std::vector<Change> changes;
		uint64_t id = 0;
	};

	bool edit(uint64_t offset, uint64_t removeLength, const uint8_t* data, size_t n);
	void apply(size_t index, size_t removeCount, const std::vector<Piece>& insert);
	void rebuildStarts(size_t fromIndex);
	size_t pieceIndex(uint64_t offset) const; // piece containing offset (pieces_.size() at the end)
	void resetToSource();
	bool writeAll(std::ostream& out, Range range, const Progress& progress, std::string& error) const;

	std::unique_ptr<ByteSource> source_;
	std::vector<uint8_t> addBuffer_;
	std::vector<Piece> pieces_;
	std::vector<uint64_t> starts_; // starts_[i] = document offset of pieces_[i]
	uint64_t size_ = 0;
	std::vector<Step> undo_, redo_;
	int groupDepth_ = 0;
	bool groupOpen_ = false;
	uint64_t nextId_ = 1;
	uint64_t stateId_ = 0;
	uint64_t savedStateId_ = 0;
	bool fixedSize_ = false;
	bool readOnly_ = false;
};

} // namespace hexlab
