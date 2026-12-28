/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#pragma once

#include <algorithm>
#include <string>
#include <vector>

/*!
 * \file RecentFiles.h
 * \brief Bounded most-recently-used file list.
 */
class RecentFiles {
public:
	explicit RecentFiles(size_t limit = 10) : limit_(limit) {}

	void add(const std::string& path) {
		if (path.empty()) return;
		items_.erase(std::remove(items_.begin(), items_.end(), path), items_.end());
		items_.insert(items_.begin(), path);
		if (items_.size() > limit_) items_.resize(limit_);
	}

	void remove(const std::string& path) {
		items_.erase(std::remove(items_.begin(), items_.end(), path), items_.end());
	}

	void clear() { items_.clear(); }
	const std::vector<std::string>& items() const { return items_; }

private:
	size_t limit_;
	std::vector<std::string> items_;
};
