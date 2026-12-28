/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of LedgerVault (private source; the program's license: LICENSE.md).
 */

/*!
 * \file ErrorReport.cpp
 * \brief Implementation of ErrorReport.h.
 */

#include "ErrorReport.h"
#include "AppInfo.h"
#include "BuildInfo.h"
#include "GuiUtils.h"
#include "I18n.h"
#include "Log.h"
#include "TimeUtils.h"
#include "UVT.h"

#include <filesystem>
#include <system_error>
#include <typeinfo>

#include <wx/app.h>
#include <wx/button.h>
#include <wx/clipbrd.h>
#include <wx/dataobj.h>
#include <wx/dialog.h>
#include <wx/platinfo.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

namespace ErrorReport {

std::string text(const std::string& operation, const std::string& detail, const std::string& context) {
	std::string t;
	t += (wxTheApp ? wxTheApp->GetAppDisplayName().ToStdString() : std::string(AppInfo::kName)) + " " + GetAppVersion() + "\n";
	t += "System: " + wxPlatformInfo::Get().GetOperatingSystemDescription().ToStdString() + "\n";
	t += "Time: " + Utils::Time::nowString(false) + "\n";
	t += "Operation: " + operation + "\n";
	t += "Error: " + (detail.empty() ? std::string("(no detail)") : detail) + "\n";
	if (!context.empty()) t += "Context: " + context + "\n";
	return t;
}

void show(wxWindow* parent, const wxString& what, const std::string& operation, const std::string& detail, const std::string& context) {
	const std::string report = text(operation, detail, context);
	Log::error("Failed: " + operation + " - " + detail + (context.empty() ? std::string() : " (" + context + ")"));
	wxDialog dlg(parent, wxID_ANY, tr("Error Report"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
	auto* s = new wxBoxSizer(wxVERTICAL);
	auto* head = new wxStaticText(&dlg, wxID_ANY, what.empty() ? tr("The operation failed.") : what);
	head->SetFont(head->GetFont().Bold());
	head->Wrap(dlg.FromDIP(560));
	s->Add(head, 0, wxALL, 12);
	auto* hint = new wxStaticText(&dlg, wxID_ANY, tr("You can copy the details below and include them when reporting this problem."));
	hint->Wrap(dlg.FromDIP(560));
	s->Add(hint, 0, wxLEFT | wxRIGHT | wxBOTTOM, 12);
	auto* box = new wxTextCtrl(&dlg, wxID_ANY, wxString::FromUTF8(report), wxDefaultPosition, dlg.FromDIP(wxSize(600, 180)), wxTE_MULTILINE | wxTE_READONLY | wxTE_DONTWRAP);
	box->SetFont(wxFont(wxFontInfo(9).Family(wxFONTFAMILY_TELETYPE)));
	s->Add(box, 1, wxEXPAND | wxLEFT | wxRIGHT, 12);
	auto* buttons = new wxBoxSizer(wxHORIZONTAL);
	auto* copy = new wxButton(&dlg, wxID_ANY, tr("Copy report"));
	auto* copied = new wxStaticText(&dlg, wxID_ANY, wxEmptyString);
	buttons->Add(copy, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
	buttons->Add(copied, 1, wxALIGN_CENTER_VERTICAL);
	buttons->Add(new wxButton(&dlg, wxID_OK, tr(UVT::CLOSE_BTN)), 0, wxALIGN_CENTER_VERTICAL);
	s->Add(buttons, 0, wxEXPAND | wxALL, 12);
	dlg.SetSizerAndFit(s);
	dlg.SetEscapeId(wxID_OK);
	copy->Bind(wxEVT_BUTTON, [&](wxCommandEvent&) {
		if (wxTheClipboard->Open()) {
			wxTheClipboard->SetData(new wxTextDataObject(wxString::FromUTF8(report)));
			wxTheClipboard->Close();
			copied->SetLabel(tr("Copied to clipboard."));
			dlg.Layout();
		}
	});
	dlg.CentreOnParent();
	dlg.ShowModal();
}

void showCurrentException(wxWindow* parent, const std::string& where) {
	std::string detail;
	try { throw; }
	catch (const std::filesystem::filesystem_error& e) { detail = std::string("file system: ") + e.what(); }
	catch (const std::system_error& e) { detail = std::string("system: ") + e.what() + " (" + std::to_string(e.code().value()) + ")"; }
	catch (const std::exception& e) { detail = std::string(typeid(e).name()) + ": " + e.what(); }
	catch (...) { detail = "unknown exception"; }
	show(parent, tr("An unexpected error occurred."), where, detail);
}

}
