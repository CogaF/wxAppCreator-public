/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of LedgerVault (private source; the program's license: LICENSE.md).
 */

#pragma once

#include <exception>
#include <string>

#include <wx/string.h>

class wxWindow;

/*!
 * \file ErrorReport.h
 * \brief A failure shown so that it can be passed on: what was being done, what went wrong, and a report to copy.
 *
 * Nothing that goes wrong may close the program: a table or column that a database made by another version does not
 * have, a file that is gone, an operation refused. The window that tried shows what failed and a report - program and
 * version, time, operation, the error and its details - in a text box with a Copy button, to paste into a message
 * to whoever looks after the program. The report is also written to the log. Never put passwords or keys in it.
 * The applications also catch whatever escapes an event handler (App / ClockApp::OnExceptionInMainLoop) and show it here.
 */
namespace ErrorReport {

	/*! \brief The text of the report (program, version, time, operation, detail, context): what show() puts in the box. */
	std::string text(const std::string& operation, const std::string& detail, const std::string& context = {});

	/*!
	 * \brief Shows that an operation failed: a sentence for the user (what), then the report to copy.
	 * operation: a short fixed English name ("clock in", "open environment"); detail: what went wrong (error key,
	 * database message ...); context: anything that helps (file, table, record, account - no secrets).
	 */
	void show(wxWindow* parent, const wxString& what, const std::string& operation, const std::string& detail, const std::string& context = {});

	/*! \brief An exception that escaped (inside a catch block: describes the current exception), shown with show(). */
	void showCurrentException(wxWindow* parent, const std::string& where);
}
