/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#include "CreatorAboutDialog.h"

#include <wx/button.h>
#include <wx/clipbrd.h>
#include <wx/dataobj.h>
#include <wx/hyperlink.h>
#include <wx/icon.h>
#include <wx/image.h>
#include <wx/msgdlg.h>
#include <wx/notebook.h>
#include <wx/panel.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/statbmp.h>
#include <wx/stattext.h>
#include <wx/stdpaths.h>
#include <wx/textctrl.h>
#include <wx/utils.h>
#include <wx/version.h>

#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace {

	std::string readTextFile(const fs::path& p, const std::string& fallback = {}) {
		std::ifstream f(p, std::ios::binary);
		if (!f) return fallback;
		std::ostringstream ss;
		ss << f.rdbuf();
		return ss.str();
	}

	std::string trimCopy(std::string s) {
		while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ')) s.pop_back();
		return s;
	}

	std::string buildSystemText(const std::string& creatorRoot) {
		std::ostringstream ss;
		ss << "Application: wxAppCreator\n"
		   << "Version: " << trimCopy(readTextFile(fs::path(creatorRoot) / "VERSION", "0.1.0")) << "\n"
		   << "Built: " << __DATE__ << " " << __TIME__ << "\n"
		   << "wxWidgets: " << wxString(wxVERSION_STRING).ToStdString() << "\n"
		   << "OS: " << wxGetOsDescription().ToStdString() << "\n"
		   << "Arch: " << (sizeof(void*) == 8 ? "x64 (64-bit)" : "x86 (32-bit)") << "\n"
		   << "Executable: " << wxStandardPaths::Get().GetExecutablePath().ToStdString() << "\n"
		   << "Creator root: " << creatorRoot << "\n";
		return ss.str();
	}

} // namespace

CreatorAboutDialog::CreatorAboutDialog(wxWindow* parent, const std::string& creatorRoot, const Engine::Catalog& catalog)
	: wxDialog(parent, wxID_ANY, "About wxAppCreator", wxDefaultPosition, wxSize(640, 480),
		wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER) {
	auto* top = new wxBoxSizer(wxVERTICAL);
	auto* book = new wxNotebook(this, wxID_ANY);

	const std::string ver = trimCopy(readTextFile(fs::path(creatorRoot) / "VERSION", "0.1.0"));

	// 1. About tab
	{
		auto* page = new wxPanel(book);
		auto* sizer = new wxBoxSizer(wxVERTICAL);
		auto* hdr = new wxBoxSizer(wxHORIZONTAL);

		const fs::path pngPath = fs::path(creatorRoot) / "art" / "app.png";
		wxBitmap bmp;
		if (fs::is_regular_file(pngPath)) {
			wxImage img(wxString::FromUTF8(pngPath.string()), wxBITMAP_TYPE_PNG);
			if (img.IsOk()) bmp = wxBitmap(img.Scale(64, 64, wxIMAGE_QUALITY_HIGH));
		}
		if (bmp.IsOk()) hdr->Add(new wxStaticBitmap(page, wxID_ANY, bmp), 0, wxRIGHT, 14);

		auto* titleCol = new wxBoxSizer(wxVERTICAL);
		auto* nameLbl = new wxStaticText(page, wxID_ANY, "wxAppCreator");
		wxFont f = nameLbl->GetFont();
		f.SetPointSize(f.GetPointSize() + 4);
		f.SetWeight(wxFONTWEIGHT_BOLD);
		nameLbl->SetFont(f);
		titleCol->Add(nameLbl, 0, wxBOTTOM, 4);
		titleCol->Add(new wxStaticText(page, wxID_ANY, "Version " + wxString::FromUTF8(ver) +
			"  (" __DATE__ ")"), 0, wxBOTTOM, 4);
		titleCol->Add(new wxStaticText(page, wxID_ANY,
			"Copyright (C) 2026 Fation Coga. All rights reserved."), 0);
		hdr->Add(titleCol, 1, wxALIGN_CENTER_VERTICAL);
		sizer->Add(hdr, 0, wxEXPAND | wxALL, 14);

		auto* desc = new wxTextCtrl(page, wxID_ANY,
			"Configurable project generator for wxWidgets C++20 applications:\n"
			"  - Choose optional modules (SQLite3MC, KeyStore, PoDoFo, Serial, PlotView, Graph2D, TrendChart, Boost, libusb...)\n"
			"  - Multi-OS (Windows, Linux, macOS) and Multi-IDE (Visual Studio, VS Code, Code::Blocks, CMake)\n"
			"  - Per-library dependency mode, dynamic/static linking, User/Machine env vars, and Dependency Doctor\n"
			"  - Languages, Themes & Accent Colors, License compatibility checks, Inno Setup installer, and Upgrade via lock file.",
			wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY | wxBORDER_NONE);
		sizer->Add(desc, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 14);
		page->SetSizer(sizer);
		book->AddPage(page, "About");
	}

	// 2. Developer tab
	{
		auto* page = new wxPanel(book);
		auto* sizer = new wxBoxSizer(wxVERTICAL);
		auto* grid = new wxFlexGridSizer(2, 8, 12);
		grid->AddGrowableCol(1, 1);
		grid->Add(new wxStaticText(page, wxID_ANY, "Author:"));
		grid->Add(new wxStaticText(page, wxID_ANY, "Fation Coga"));
		grid->Add(new wxStaticText(page, wxID_ANY, "License:"));
		grid->Add(new wxStaticText(page, wxID_ANY, "Proprietary (All rights reserved)"));
		grid->Add(new wxStaticText(page, wxID_ANY, "Repository:"));
		grid->Add(new wxHyperlinkCtrl(page, wxID_ANY, "https://github.com/CogaF/wxAppCreator",
			"https://github.com/CogaF/wxAppCreator"));
		grid->Add(new wxStaticText(page, wxID_ANY, "Issues:"));
		grid->Add(new wxHyperlinkCtrl(page, wxID_ANY, "https://github.com/CogaF/wxAppCreator/issues",
			"https://github.com/CogaF/wxAppCreator/issues"));
		sizer->Add(grid, 0, wxEXPAND | wxALL, 14);
		page->SetSizer(sizer);
		book->AddPage(page, "Developer");
	}

	// 3. Dependencies tab
	{
		auto* page = new wxScrolledWindow(book);
		page->SetScrollRate(10, 10);
		auto* sizer = new wxBoxSizer(wxVERTICAL);
		sizer->Add(new wxStaticText(page, wxID_ANY,
			wxString::Format("Creator built with %s.\nCatalog libraries supported in generated projects:", wxVERSION_STRING)),
			0, wxALL, 10);

		auto* grid = new wxFlexGridSizer(4, 6, 12);
		grid->Add(new wxStaticText(page, wxID_ANY, "Library"));
		grid->Add(new wxStaticText(page, wxID_ANY, "Version"));
		grid->Add(new wxStaticText(page, wxID_ANY, "License"));
		grid->Add(new wxStaticText(page, wxID_ANY, "Home"));
		for (const auto& [id, lib] : catalog.libraries) {
			grid->Add(new wxStaticText(page, wxID_ANY, wxString::FromUTF8(lib.name)));
			grid->Add(new wxStaticText(page, wxID_ANY, wxString::FromUTF8(lib.version)));
			grid->Add(new wxStaticText(page, wxID_ANY, wxString::FromUTF8(lib.license)));
			if (!lib.url.empty())
				grid->Add(new wxHyperlinkCtrl(page, wxID_ANY, wxString::FromUTF8(lib.url), wxString::FromUTF8(lib.url)));
			else
				grid->Add(new wxStaticText(page, wxID_ANY, "-"));
		}
		sizer->Add(grid, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
		page->SetSizer(sizer);
		book->AddPage(page, "Dependencies");
	}

	// 4. Changes tab
	{
		auto* page = new wxPanel(book);
		auto* sizer = new wxBoxSizer(wxVERTICAL);
		const std::string changelog = readTextFile(fs::path(creatorRoot) / "CHANGELOG.md", "No CHANGELOG.md found.");
		auto* txt = new wxTextCtrl(page, wxID_ANY, wxString::FromUTF8(changelog),
			wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY | wxHSCROLL);
		sizer->Add(txt, 1, wxEXPAND | wxALL, 10);
		page->SetSizer(sizer);
		book->AddPage(page, "Changes");
	}

	// 5. System tab
	{
		auto* page = new wxPanel(book);
		auto* sizer = new wxBoxSizer(wxVERTICAL);
		const std::string sysText = buildSystemText(creatorRoot);
		auto* txt = new wxTextCtrl(page, wxID_ANY, wxString::FromUTF8(sysText),
			wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
		sizer->Add(txt, 1, wxEXPAND | wxALL, 10);

		auto* copyBtn = new wxButton(page, wxID_ANY, "Copy to Clipboard");
		copyBtn->Bind(wxEVT_BUTTON, [sysText, this](wxCommandEvent&) {
			if (wxTheClipboard->Open()) {
				wxTheClipboard->SetData(new wxTextDataObject(wxString::FromUTF8(sysText)));
				wxTheClipboard->Close();
				wxMessageBox("System information copied to clipboard.", "About", wxOK | wxICON_INFORMATION, this);
			}
		});
		sizer->Add(copyBtn, 0, wxLEFT | wxRIGHT | wxBOTTOM, 10);
		page->SetSizer(sizer);
		book->AddPage(page, "System");
	}

	top->Add(book, 1, wxEXPAND | wxALL, 8);
	auto* btns = CreateButtonSizer(wxOK);
	if (btns) top->Add(btns, 0, wxALIGN_RIGHT | wxRIGHT | wxBOTTOM, 8);
	SetSizer(top);
	CentreOnParent();
}
