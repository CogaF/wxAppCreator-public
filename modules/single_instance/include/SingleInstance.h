/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#pragma once

#include <wx/snglinst.h>
#include <memory>
#include <string>

/*!
 * \file SingleInstance.h
 * \brief Prevents a second copy of the application from starting.
 */
class SingleInstanceGuard {
public:
	explicit SingleInstanceGuard(const std::string& lockName)
		: checker_(std::make_unique<wxSingleInstanceChecker>(wxString::FromUTF8(lockName))) {}

	bool isAnotherRunning() const { return checker_ && checker_->IsAnotherRunning(); }

private:
	std::unique_ptr<wxSingleInstanceChecker> checker_;
};
