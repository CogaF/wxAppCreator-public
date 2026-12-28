/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#include "WizardFrame.h"
#include "CreatorAboutDialog.h"
#include "ProjectConfigJson.h"
#include "Resolver.h"

#include <wx/app.h>
#include <wx/button.h>
#include <wx/colordlg.h>
#include <wx/dirdlg.h>
#include <wx/filedlg.h>
#include <wx/icon.h>
#include <wx/listctrl.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/panel.h>
#include <wx/scrolwin.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/splitter.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/stdpaths.h>
#include <wx/utils.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#endif

namespace fs = std::filesystem;

namespace {

	enum {
		ID_QUICK_ALL = wxID_HIGHEST + 100,
		ID_QUICK_X64,
		ID_QUICK_REL_DBG
	};

	std::string makeIdentifier(const std::string& name) {
		std::string out;
		bool capNext = true;
		for (unsigned char c : name) {
			if (std::isalnum(c)) {
				out += capNext ? static_cast<char>(std::toupper(c)) : static_cast<char>(c);
				capNext = false;
			}
			else {
				capNext = true;
			}
		}
		if (!out.empty() && std::isdigit(static_cast<unsigned char>(out[0])))
			out.insert(out.begin(), 'A');
		return out;
	}

	std::string trim(const std::string& s) {
		size_t a = 0;
		while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
		size_t b = s.size();
		while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
		return s.substr(a, b - a);
	}

	bool isValidProjectIdentifier(const std::string& id) {
		if (id.empty()) return false;
		const unsigned char c0 = static_cast<unsigned char>(id[0]);
		if (!(std::isalpha(c0) || c0 == '_')) return false;
		for (size_t i = 1; i < id.size(); ++i) {
			const unsigned char c = static_cast<unsigned char>(id[i]);
			if (!(std::isalnum(c) || c == '_')) return false;
		}
		return true;
	}

} // namespace

WizardFrame::WizardFrame(const std::string& creatorRoot, Engine::Catalog catalog)
	: wxFrame(nullptr, wxID_ANY, "wxAppCreator", wxDefaultPosition, wxSize(980, 680)),
	  root_(creatorRoot),
	  catalog_(std::move(catalog)) {
	cfg_.builds = Engine::AllBuildTargets();
	cfg_.languages = { "en", "it" };
	cfg_.modules = Engine::DefaultSelection(catalog_);

	const std::string bundledRoot = Engine::FindBundledDependenciesRoot(
		root_, wxStandardPaths::Get().GetExecutablePath().ToStdString());
	if (!bundledRoot.empty()) {
		Engine::ScanDependenciesRoot(catalog_, cfg_, bundledRoot);
	}

	loadUiPrefs();
	buildMenus();
	buildUi();
	CreateStatusBar(2);
	SetStatusText(wxString::FromUTF8(bundledRoot.empty() ? std::string("Ready") : ("Ready (bundle: " + bundledRoot + ")")), 0);
	loadConfigToUi();
#ifdef _WIN32
	SetIcon(wxICON(appicon));
#else
	const fs::path png = fs::path(root_) / "art" / "app.png";
	if (fs::is_regular_file(png)) {
		wxIcon ic;
		if (ic.LoadFile(wxString::FromUTF8(png.string()), wxBITMAP_TYPE_PNG)) SetIcon(ic);
	}
#endif
	applyUiTheme();
	SetMinSize(wxSize(860, 580));
	Centre();
}

void WizardFrame::buildMenus() {
	auto* fileMenu = new wxMenu();
	fileMenu->Append(wxID_OPEN, "&Load JSON...\tCtrl+O");
	fileMenu->Append(wxID_SAVE, "&Save JSON...\tCtrl+S");
	const int idUpgrade = wxWindow::NewControlId();
	fileMenu->Append(idUpgrade, "&Upgrade Existing Project...");
	fileMenu->AppendSeparator();
	fileMenu->Append(wxID_EXIT, "E&xit\tAlt+F4");

	auto* viewMenu = new wxMenu();
	const int idThemeSys = wxWindow::NewControlId();
	const int idThemeLight = wxWindow::NewControlId();
	const int idThemeDark = wxWindow::NewControlId();
	const int idPickAccent = wxWindow::NewControlId();
	const int idRestart = wxWindow::NewControlId();
	viewMenu->AppendRadioItem(idThemeSys, "Theme: &System");
	viewMenu->AppendRadioItem(idThemeLight, "Theme: &Light");
	viewMenu->AppendRadioItem(idThemeDark, "Theme: &Dark");
	viewMenu->AppendSeparator();
	viewMenu->Append(idPickAccent, "Accent &Color...");
	viewMenu->AppendSeparator();
	viewMenu->Append(idRestart, "&Restart App Now");

	auto* toolsMenu = new wxMenu();
	const int idDoctor = wxWindow::NewControlId();
	const int idDryRun = wxWindow::NewControlId();
	const int idGen = wxWindow::NewControlId();
	toolsMenu->Append(idDoctor, "&Dependency Doctor...");
	toolsMenu->Append(idDryRun, "Dry Run &Preview\tF5");
	toolsMenu->Append(idGen, "&Generate Project\tCtrl+G");

	auto* helpMenu = new wxMenu();
	helpMenu->Append(wxID_ABOUT, "&About wxAppCreator...");

	auto* bar = new wxMenuBar();
	bar->Append(fileMenu, "&File");
	bar->Append(viewMenu, "&View");
	bar->Append(toolsMenu, "&Tools");
	bar->Append(helpMenu, "&Help");
	SetMenuBar(bar);

	Bind(wxEVT_MENU, &WizardFrame::onLoadJson, this, wxID_OPEN);
	Bind(wxEVT_MENU, &WizardFrame::onSaveJson, this, wxID_SAVE);
	Bind(wxEVT_MENU, [this](wxCommandEvent&) { Close(); }, wxID_EXIT);
	Bind(wxEVT_MENU, [this](wxCommandEvent&) {
		wxDirDialog dlg(this, "Select existing project folder containing wxappcreator.lock");
		if (dlg.ShowModal() != wxID_OK) return;
		const Engine::GenerateReport rep = Engine::UpgradeProject(catalog_, root_, dlg.GetPath().ToStdString(), false);
		if (rep.ok) wxMessageBox("Upgraded " + wxString::Format("%zu", rep.files.size()) + " file(s).", "Upgrade", wxOK | wxICON_INFORMATION, this);
		else {
			std::string msg;
			for (const auto& e : rep.errors) msg += e + "\n";
			wxMessageBox(wxString::FromUTF8(msg), "Upgrade", wxOK | wxICON_ERROR, this);
		}
	}, idUpgrade);
	Bind(wxEVT_MENU, [this](wxCommandEvent&) { uiTheme_ = "system"; if (uiThemeChoice_) uiThemeChoice_->SetSelection(0); saveUiPrefs(); applyUiTheme(); }, idThemeSys);
	Bind(wxEVT_MENU, [this](wxCommandEvent&) { uiTheme_ = "light";  if (uiThemeChoice_) uiThemeChoice_->SetSelection(1); saveUiPrefs(); applyUiTheme(); }, idThemeLight);
	Bind(wxEVT_MENU, [this](wxCommandEvent&) { uiTheme_ = "dark";   if (uiThemeChoice_) uiThemeChoice_->SetSelection(2); saveUiPrefs(); applyUiTheme(); }, idThemeDark);
	Bind(wxEVT_MENU, [this](wxCommandEvent&) {
		wxColourData data;
		wxColour cur;
		if (cur.Set(wxString::FromUTF8(uiAccentHex_))) data.SetColour(cur);
		wxColourDialog dlg(this, &data);
		if (dlg.ShowModal() == wxID_OK) {
			uiAccentHex_ = dlg.GetColourData().GetColour().GetAsString(wxC2S_HTML_SYNTAX).ToStdString();
			saveUiPrefs();
			applyUiTheme();
		}
	}, idPickAccent);
	Bind(wxEVT_MENU, [this](wxCommandEvent&) { restartApp(); }, idRestart);
	Bind(wxEVT_MENU, [this](wxCommandEvent&) { onDoctor(); }, idDoctor);
	Bind(wxEVT_MENU, &WizardFrame::onDryRun, this, idDryRun);
	Bind(wxEVT_MENU, &WizardFrame::onGenerate, this, idGen);
	Bind(wxEVT_MENU, [this](wxCommandEvent&) { onAbout(); }, wxID_ABOUT);
}

void WizardFrame::buildUi() {
	mainNotebook_ = new wxAuiNotebook(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
		wxAUI_NB_TOP | wxAUI_NB_SCROLL_BUTTONS);
	auto* rootPanel = new wxPanel(mainNotebook_);
	creatorPage_ = rootPanel;
	auto* mainSizer = new wxBoxSizer(wxVERTICAL);

	// Top bar: presets + Load/Save JSON + Theme + Tone
	auto* topBar = new wxBoxSizer(wxHORIZONTAL);
	topBar->Add(new wxStaticText(rootPanel, wxID_ANY, "Preset:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
	presetChoice_ = new wxChoice(rootPanel, wxID_ANY);
	presetChoice_->Append("(custom)");
	std::error_code ec;
	const fs::path pdir = fs::path(root_) / "presets";
	if (fs::is_directory(pdir, ec)) {
		for (const auto& e : fs::directory_iterator(pdir, ec)) {
			if (e.is_regular_file() && e.path().extension() == ".json")
				presetChoice_->Append(wxString::FromUTF8(e.path().stem().string()));
		}
	}
	presetChoice_->SetSelection(0);
	topBar->Add(presetChoice_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);

	auto* loadBtn = new wxButton(rootPanel, wxID_ANY, "Load JSON...");
	auto* saveBtn = new wxButton(rootPanel, wxID_ANY, "Save JSON...");
	auto* upgradeBtn = new wxButton(rootPanel, wxID_ANY, "Upgrade Project...");
	topBar->Add(loadBtn, 0, wxRIGHT, 6);
	topBar->Add(saveBtn, 0, wxRIGHT, 6);
	topBar->Add(upgradeBtn, 0);
	upgradeBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		wxDirDialog dlg(this, "Select existing project folder containing wxappcreator.lock");
		if (dlg.ShowModal() != wxID_OK) return;
		const Engine::GenerateReport rep = Engine::UpgradeProject(catalog_, root_, dlg.GetPath().ToStdString(), false);
		if (rep.ok) {
			wxMessageBox("Upgraded " + wxString::Format("%zu", rep.files.size()) + " file(s).",
				"Upgrade Project", wxOK | wxICON_INFORMATION, this);
		}
		else {
			std::string msg;
			for (const auto& e : rep.errors) msg += e + "\n";
			wxMessageBox(wxString::FromUTF8(msg), "Upgrade Project", wxOK | wxICON_ERROR, this);
		}
	});
	topBar->AddStretchSpacer(1);
	topBar->Add(new wxStaticText(rootPanel, wxID_ANY, "Theme:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
	uiThemeChoice_ = new wxChoice(rootPanel, wxID_ANY);
	uiThemeChoice_->Append("System");
	uiThemeChoice_->Append("Light");
	uiThemeChoice_->Append("Dark");
	uiThemeChoice_->SetSelection(uiTheme_ == "light" ? 1 : (uiTheme_ == "dark" ? 2 : 0));
	uiThemeChoice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
		const int s = uiThemeChoice_->GetSelection();
		uiTheme_ = (s == 1) ? "light" : (s == 2 ? "dark" : "system");
		saveUiPrefs();
		applyUiTheme();
	});
	topBar->Add(uiThemeChoice_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);

	topBar->Add(new wxStaticText(rootPanel, wxID_ANY, "Tone:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
	uiToneChoice_ = new wxChoice(rootPanel, wxID_ANY);
	const char* toneLabels[] = { "wx Blue", "Emerald", "Amber", "Violet", "Rose", "Custom..." };
	const char* toneHexes[]  = { "#38BDF8", "#10B981", "#F59E0B", "#8B5CF6", "#F43F5E", "" };
	for (const char* lbl : toneLabels) uiToneChoice_->Append(lbl);
	int toneIdx = 0;
	for (int i = 0; i < 5; ++i) {
		if (uiAccentHex_ == toneHexes[i]) { toneIdx = i; break; }
		if (i == 4) toneIdx = 5;
	}
	uiToneChoice_->SetSelection(toneIdx);
	uiToneChoice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
		const char* hexes[] = { "#38BDF8", "#10B981", "#F59E0B", "#8B5CF6", "#F43F5E" };
		const int s = uiToneChoice_->GetSelection();
		if (s >= 0 && s < 5) {
			uiAccentHex_ = hexes[s];
		}
		else {
			wxColourData data;
			wxColour cur;
			if (cur.Set(wxString::FromUTF8(uiAccentHex_))) data.SetColour(cur);
			wxColourDialog dlg(this, &data);
			if (dlg.ShowModal() == wxID_OK)
				uiAccentHex_ = dlg.GetColourData().GetColour().GetAsString(wxC2S_HTML_SYNTAX).ToStdString();
		}
		saveUiPrefs();
		applyUiTheme();
	});
	topBar->Add(uiToneChoice_, 0, wxALIGN_CENTER_VERTICAL);
	mainSizer->Add(topBar, 0, wxEXPAND | wxALL, 10);

	accentStrip_ = new wxPanel(rootPanel, wxID_ANY, wxDefaultPosition, wxSize(-1, 4));
	mainSizer->Add(accentStrip_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

	// Body: left step list + right simplebook
	auto* body = new wxBoxSizer(wxHORIZONTAL);
	stepList_ = new wxListBox(rootPanel, wxID_ANY, wxDefaultPosition, wxSize(190, -1));
	book_ = new wxSimplebook(rootPanel);

	const struct { const char* title; wxWindow* page; } pages[] = {
		{ "1. Identity",          createIdentityPage(book_) },
		{ "2. OS, IDEs & Builds", createBuildsPage(book_) },
		{ "3. Modules",           createModulesPage(book_) },
		{ "4. Languages",       createLanguagesPage(book_) },
		{ "5. Themes & Colors", createThemesPage(book_) },
		{ "6. License",         createLicensePage(book_) },
		{ "7. Dependencies",    createDependenciesPage(book_) },
		{ "8. Git & Installer", createGitInstallerPage(book_) },
		{ "9. Preview & Build", createPreviewPage(book_) },
	};
	for (const auto& p : pages) {
		stepList_->Append(p.title);
		book_->AddPage(p.page, p.title);
	}
	stepList_->SetSelection(0);

	body->Add(stepList_, 0, wxEXPAND | wxRIGHT, 10);
	body->Add(book_, 1, wxEXPAND);
	mainSizer->Add(body, 1, wxEXPAND | wxLEFT | wxRIGHT, 10);

	// Bottom navigation
	auto* nav = new wxBoxSizer(wxHORIZONTAL);
	nav->AddStretchSpacer(1);
	backBtn_ = new wxButton(rootPanel, wxID_BACKWARD, "< Back");
	nextBtn_ = new wxButton(rootPanel, wxID_FORWARD, "Next >");
	backBtn_->Enable(false);
	nav->Add(backBtn_, 0, wxRIGHT, 8);
	nav->Add(nextBtn_, 0);
	mainSizer->Add(nav, 0, wxEXPAND | wxALL, 10);

	rootPanel->SetSizer(mainSizer);
	mainNotebook_->AddPage(rootPanel, "App Creator", true);

	mainNotebook_->Bind(wxEVT_AUINOTEBOOK_PAGE_CHANGED, [this](wxAuiNotebookEvent& evt) {
		const int sel = evt.GetSelection();
		wxWindow* pg = (sel != wxNOT_FOUND) ? mainNotebook_->GetPage(static_cast<size_t>(sel)) : nullptr;
		long style = mainNotebook_->GetWindowStyleFlag();
		if (pg == creatorPage_ || pg == doctorPanel_) style &= ~wxAUI_NB_CLOSE_ON_ACTIVE_TAB;
		else style |= wxAUI_NB_CLOSE_ON_ACTIVE_TAB;
		mainNotebook_->SetWindowStyleFlag(style);
		mainNotebook_->Refresh();
	});

	mainNotebook_->Bind(wxEVT_AUINOTEBOOK_PAGE_CLOSE, [this](wxAuiNotebookEvent& evt) {
		const int idx = evt.GetSelection();
		if (idx == wxNOT_FOUND) return;
		wxWindow* pg = mainNotebook_->GetPage(static_cast<size_t>(idx));
		if (pg == creatorPage_ || pg == doctorPanel_) {
			evt.Veto();
			return;
		}
		if (pg == detachedLogPane_) {
			evt.Veto();
			mainNotebook_->RemovePage(static_cast<size_t>(idx));
			detachedLogPane_ = nullptr;
			if (doctorPanel_) {
				doctorPanel_->reattachLogPane();
				const int docIdx = mainNotebook_->GetPageIndex(doctorPanel_);
				if (docIdx != wxNOT_FOUND) mainNotebook_->SetSelection(static_cast<size_t>(docIdx));
			}
			return;
		}
		if (pg == doctorPanel_) {
			if (doctorPanel_->isBusy()) {
				wxMessageBox("A Dependency Doctor task is still running. Please wait for it to finish.",
					"Dependency Doctor", wxOK | wxICON_INFORMATION, this);
				evt.Veto();
				return;
			}
			if (detachedLogPane_) {
				const int logIdx = mainNotebook_->GetPageIndex(detachedLogPane_);
				if (logIdx != wxNOT_FOUND) mainNotebook_->RemovePage(static_cast<size_t>(logIdx));
				detachedLogPane_ = nullptr;
				doctorPanel_->reattachLogPane();
			}
			doctorPanel_ = nullptr;
		}
	});

	auto* frameSizer = new wxBoxSizer(wxVERTICAL);
	frameSizer->Add(mainNotebook_, 1, wxEXPAND);
	SetSizer(frameSizer);

	stepList_->Bind(wxEVT_LISTBOX, &WizardFrame::onStepChanged, this);
	backBtn_->Bind(wxEVT_BUTTON, &WizardFrame::onBack, this);
	nextBtn_->Bind(wxEVT_BUTTON, &WizardFrame::onNext, this);
	presetChoice_->Bind(wxEVT_CHOICE, &WizardFrame::onPresetSelected, this);
	loadBtn->Bind(wxEVT_BUTTON, &WizardFrame::onLoadJson, this);
	saveBtn->Bind(wxEVT_BUTTON, &WizardFrame::onSaveJson, this);

	onDoctor();
	mainNotebook_->SetSelection(0);
}

wxWindow* WizardFrame::createIdentityPage(wxWindow* parent) {
	auto* page = new wxScrolledWindow(parent);
	identityPage_ = page;
	page->SetScrollRate(10, 10);
	auto* grid = new wxFlexGridSizer(2, 8, 12);
	grid->AddGrowableCol(1, 1);

	auto addRow = [&](const char* label, wxTextCtrl*& ctrl, bool multiline = false) {
		grid->Add(new wxStaticText(page, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
		long style = multiline ? (wxTE_MULTILINE) : 0;
		ctrl = new wxTextCtrl(page, wxID_ANY, "", wxDefaultPosition,
			multiline ? wxSize(-1, 64) : wxDefaultSize, style);
		grid->Add(ctrl, 1, wxEXPAND);
	};

	addRow("Application name:", appNameCtrl_);
	addRow("Project identifier:", idCtrl_);
	appNameCtrl_->SetHint("e.g. Reactor Control");
	idCtrl_->SetHint("e.g. ReactorControl");

	grid->Add(new wxStaticText(page, wxID_ANY, "Destination folder:"), 0, wxALIGN_CENTER_VERTICAL);
	auto* destRow = new wxBoxSizer(wxHORIZONTAL);
	destCtrl_ = new wxTextCtrl(page, wxID_ANY);
	destCtrl_->SetHint("Select output folder...");
	auto* browseBtn = new wxButton(page, wxID_ANY, "Browse...");
	destRow->Add(destCtrl_, 1, wxEXPAND | wxRIGHT, 6);
	destRow->Add(browseBtn, 0);
	grid->Add(destRow, 1, wxEXPAND);

	addRow("Author:", authorCtrl_);
	addRow("Copyright holder:", holderCtrl_);
	addRow("Contact e-mail:", contactCtrl_);
	addRow("Website URL:", websiteCtrl_);
	addRow("Issues URL:", issuesCtrl_);
	addRow("Developer page:", devPageCtrl_);
	addRow("Description:", descCtrl_, true);
	addRow("Icon top word:", iconTopCtrl_);
	addRow("Icon bottom word:", iconBottomCtrl_);

	identityErrorLbl_ = new wxStaticText(page, wxID_ANY, "");
	{
		wxFont f = identityErrorLbl_->GetFont();
		f.MakeBold();
		identityErrorLbl_->SetFont(f);
	}
	identityErrorLbl_->Hide();

	auto* wrap = new wxBoxSizer(wxVERTICAL);
	wrap->Add(identityErrorLbl_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);
	wrap->Add(grid, 1, wxEXPAND | wxALL, 12);
	page->SetSizer(wrap);

	browseBtn->Bind(wxEVT_BUTTON, &WizardFrame::onBrowseDest, this);
	appNameCtrl_->Bind(wxEVT_TEXT, &WizardFrame::onAppNameChanged, this);
	idCtrl_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
		if (idCtrl_->HasFocus()) idManuallyEdited_ = !trim(idCtrl_->GetValue().ToStdString()).empty();
		clearFieldError(idCtrl_, "e.g. ReactorControl");
	});
	destCtrl_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
		clearFieldError(destCtrl_, "Select output folder...");
	});
	return page;
}

wxWindow* WizardFrame::createBuildsPage(wxWindow* parent) {
	auto* page = new wxPanel(parent);
	auto* sizer = new wxBoxSizer(wxVERTICAL);

	auto* topRow = new wxBoxSizer(wxHORIZONTAL);
	auto* osBox = new wxStaticBoxSizer(wxVERTICAL, page, "Target OS");
	for (const auto& item : { std::pair{"windows", "Windows"}, std::pair{"linux", "Linux"}, std::pair{"macos", "macOS"} }) {
		auto* cb = new wxCheckBox(page, wxID_ANY, item.second);
		osChecks_[item.first] = cb;
		osBox->Add(cb, 0, wxALL, 3);
	}
	auto* ideBox = new wxStaticBoxSizer(wxVERTICAL, page, "IDEs (multi-OS / multi-IDE uses projects/<win|lin|mac>/<ide>/)");
	for (const auto& item : { std::pair{"vs", "Visual Studio (.sln / .vcxproj)"},
	                          std::pair{"vscode", "VS Code (.vscode/ + CMake)"},
	                          std::pair{"codeblocks", "Code::Blocks (.cbp)"},
	                          std::pair{"cmake", "CMake (CMakeLists.txt + Presets)"} }) {
		auto* cb = new wxCheckBox(page, wxID_ANY, item.second);
		ideChecks_[item.first] = cb;
		ideBox->Add(cb, 0, wxALL, 3);
	}
	topRow->Add(osBox, 1, wxEXPAND | wxRIGHT, 8);
	topRow->Add(ideBox, 2, wxEXPAND);
	sizer->Add(topRow, 0, wxEXPAND | wxALL, 12);

	auto* quickRow = new wxBoxSizer(wxHORIZONTAL);
	auto* allBtn = new wxButton(page, ID_QUICK_ALL, "All (8)");
	auto* x64Btn = new wxButton(page, ID_QUICK_X64, "x64 only");
	auto* rdBtn = new wxButton(page, ID_QUICK_REL_DBG, "x64 Debug + Release");
	quickRow->Add(allBtn, 0, wxRIGHT, 6);
	quickRow->Add(x64Btn, 0, wxRIGHT, 6);
	quickRow->Add(rdBtn, 0);
	sizer->Add(quickRow, 0, wxLEFT | wxRIGHT | wxBOTTOM, 12);

	auto* box = new wxStaticBoxSizer(wxVERTICAL, page, "Visual Studio Configurations");
	for (const auto& bt : Engine::AllBuildTargets()) {
		const std::string label = bt.platform + "  " + bt.config;
		auto* cb = new wxCheckBox(page, wxID_ANY, label);
		buildChecks_.push_back(cb);
		box->Add(cb, 0, wxALL, 3);
	}
	sizer->Add(box, 0, wxEXPAND | wxLEFT | wxRIGHT, 12);
	page->SetSizer(sizer);

	allBtn->Bind(wxEVT_BUTTON, &WizardFrame::onBuildsQuick, this);
	x64Btn->Bind(wxEVT_BUTTON, &WizardFrame::onBuildsQuick, this);
	rdBtn->Bind(wxEVT_BUTTON, &WizardFrame::onBuildsQuick, this);
	return page;
}

wxWindow* WizardFrame::createModulesPage(wxWindow* parent) {
	auto* page = new wxPanel(parent);
	auto* sizer = new wxBoxSizer(wxVERTICAL);

	// Top action toolbar
	auto* btnRow = new wxBoxSizer(wxHORIZONTAL);
	auto* installedBtn = new wxButton(page, wxID_ANY, "Select Installed Only");
	installedBtn->SetToolTip("Check only libraries and tied modules actually found on this PC (plus Core built-in modules)");
	auto* selAllBtn = new wxButton(page, wxID_ANY, "Select All");
	auto* deselAllBtn = new wxButton(page, wxID_ANY, "Deselect All");
	auto* defBtn = new wxButton(page, wxID_ANY, "Defaults");
	auto* scanLibsBtn = new wxButton(page, wxID_ANY, "Refresh Lib Status");
	btnRow->Add(installedBtn, 0, wxRIGHT, 6);
	btnRow->Add(selAllBtn, 0, wxRIGHT, 6);
	btnRow->Add(deselAllBtn, 0, wxRIGHT, 6);
	btnRow->Add(defBtn, 0, wxRIGHT, 6);
	btnRow->Add(scanLibsBtn, 0);
	sizer->Add(btnRow, 0, wxLEFT | wxRIGHT | wxTOP, 8);

	// Filter + show all row
	auto* filterRow = new wxBoxSizer(wxHORIZONTAL);
	filterRow->Add(new wxStaticText(page, wxID_ANY, "Filter:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
	modulesFilterCtrl_ = new wxTextCtrl(page, wxID_ANY);
	modulesFilterCtrl_->SetHint("Search library id, name, env var, or tied module...");
	showAllModulesCheck_ = new wxCheckBox(page, wxID_ANY, "Show all modules on right (instead of only selected library's modules)");
	showAllModulesCheck_->SetValue(false);
	filterRow->Add(modulesFilterCtrl_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
	filterRow->Add(showAllModulesCheck_, 0, wxALIGN_CENTER_VERTICAL);
	sizer->Add(filterRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 6);

	// Split window: Libraries on Left <-> Tied Modules on Right
	auto* splitter = new wxSplitterWindow(page, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxSP_3D | wxSP_LIVE_UPDATE);
	splitter->SetMinimumPaneSize(220);

	// ---- Left Pane: Libraries + Core ----
	auto* leftPane = new wxPanel(splitter);
	auto* leftSizer = new wxBoxSizer(wxVERTICAL);
	auto* leftHdr = new wxStaticText(leftPane, wxID_ANY, "Libraries (click to open tied modules, check to enable):");
	leftHdr->SetFont(leftHdr->GetFont().Bold());
	leftSizer->Add(leftHdr, 0, wxALL, 4);

	libsScroll_ = new wxScrolledWindow(leftPane, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL | wxBORDER_THEME);
	libsScroll_->SetScrollRate(0, 12);
	auto* libsListSizer = new wxBoxSizer(wxVERTICAL);

	auto makeLibRow = [&](const std::string& key, const std::string& label, const std::string& tooltip, bool isCore) {
		auto* rowPanel = new wxPanel(libsScroll_, wxID_ANY);
		auto* rSizer = new wxBoxSizer(wxHORIZONTAL);

		std::string safeLbl = label;
		for (size_t pos = 0; (pos = safeLbl.find('&', pos)) != std::string::npos; pos += 2)
			safeLbl.replace(pos, 1, "&&");

		auto* cb = new wxCheckBox(rowPanel, wxID_ANY, wxString::FromUTF8(safeLbl));
		cb->SetToolTip(wxString::FromUTF8(tooltip));
		auto* badge = new wxStaticText(rowPanel, wxID_ANY, isCore ? "[Core]" : "[...]");
		badge->SetFont(badge->GetFont().Smaller());

		rSizer->Add(cb, 1, wxALIGN_CENTER_VERTICAL | wxLEFT | wxTOP | wxBOTTOM, 3);
		rSizer->Add(badge, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxLEFT, 6);
		rowPanel->SetSizer(rSizer);

		libRowPanels_[key] = rowPanel;
		libChecks_[key] = cb;
		libStatusLabels_[key] = badge;
		libsListSizer->Add(rowPanel, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 2);

		auto onRowClick = [this, key](wxMouseEvent& evt) {
			selectLibraryNode(key);
			evt.Skip();
		};
		rowPanel->Bind(wxEVT_LEFT_DOWN, onRowClick);
		badge->Bind(wxEVT_LEFT_DOWN, onRowClick);

		cb->Bind(wxEVT_CHECKBOX, [this, key](wxCommandEvent& evt) {
			const bool enable = evt.IsChecked();
			if (enable && (key == "freeglut" || key == "glfw")) {
				const std::string peerKey = (key == "freeglut") ? "glfw" : "freeglut";
				auto peerIt = libChecks_.find(peerKey);
				if (peerIt != libChecks_.end() && peerIt->second && peerIt->second->GetValue()) {
					const wxString curName = (key == "freeglut") ? "FreeGLUT" : "GLFW";
					const wxString peerName = (peerKey == "freeglut") ? "FreeGLUT" : "GLFW";
					wxMessageDialog dlg(this,
						wxString::Format(
							"%s and %s are both OpenGL window toolkits and conflict if both are active.\n\n"
							"Remove %s and keep %s?\n"
							"(Click No to keep %s and cancel this selection.)",
							curName, peerName, peerName, curName, peerName),
						"Library Conflict",
						wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION);
					if (dlg.ShowModal() == wxID_YES) {
						peerIt->second->SetValue(false);
						for (auto& [mid, mcb] : moduleChecks_) {
							const Engine::Module* mod = catalog_.module(mid);
							if (!mod) continue;
							if (std::find(mod->libraries.begin(), mod->libraries.end(), peerKey) != mod->libraries.end()) {
								mcb->SetValue(false);
							}
						}
					} else {
						libChecks_[key]->SetValue(false);
						syncLibraryChecksFromModules();
						refreshModulesSummary();
						return;
					}
				}
			}
			selectLibraryNode(key);
			if (key == "__core__") {
				for (auto& [mid, mcb] : moduleChecks_) {
					const Engine::Module* mod = catalog_.module(mid);
					if (!mod || !mod->libraries.empty()) continue;
					if (mod->required) { mcb->SetValue(true); continue; }
					mcb->SetValue(enable);
				}
			}
			else if (key == "wxwidgets") {
				if (!enable) {
					libChecks_[key]->SetValue(true); // Core GUI framework stays active
				}
			}
			else {
				// Toggle all modules tied directly to this library
				for (auto& [mid, mcb] : moduleChecks_) {
					const Engine::Module* mod = catalog_.module(mid);
					if (!mod) continue;
					const bool tied = std::find(mod->libraries.begin(), mod->libraries.end(), key) != mod->libraries.end();
					if (!tied) continue;
					if (mod->required) { mcb->SetValue(true); continue; }
					if (enable) {
						if (!mod->group.empty()) {
							bool peerActive = false;
							for (const auto& [oid, ocb] : moduleChecks_) {
								if (oid == mid) continue;
								const Engine::Module* omod = catalog_.module(oid);
								if (omod && omod->group == mod->group && ocb->GetValue()) {
									peerActive = true;
									break;
								}
							}
							if (!peerActive || mod->selectedByDefault) {
								if (mod->selectedByDefault) {
									for (auto& [oid, ocb] : moduleChecks_) {
										if (oid == mid) continue;
										const Engine::Module* omod = catalog_.module(oid);
										if (omod && omod->group == mod->group) ocb->SetValue(false);
									}
								}
								mcb->SetValue(true);
							}
						}
						else {
							mcb->SetValue(true);
						}
					}
					else {
						mcb->SetValue(false);
					}
				}
			}
			syncLibraryChecksFromModules();
			refreshModulesSummary();
		});
	};

	makeLibRow("__core__", "Core Built-in Modules", "App features requiring no third-party C++ libraries (JSON, Log, Checksums, Graph2D, ...)", true);
	for (const auto& [libId, lib] : catalog_.libraries) {
		std::string tip = lib.name + " (" + libId + ")\nEnv: " + lib.envVar
			+ "\nLicense: " + lib.license + "\nVersion: " + lib.version;
		if (lib.x64Only) {
			tip += "\nArchitecture: 64-bit (x64) only — omitted in 32-bit (Win32) builds.";
		}
		std::string rowLbl = lib.name + " (" + libId + ")";
		if (lib.x64Only) rowLbl += " [x64 only]";
		makeLibRow(libId, rowLbl, tip, false);
	}

	libsScroll_->SetSizer(libsListSizer);
	leftSizer->Add(libsScroll_, 1, wxEXPAND);
	leftPane->SetSizer(leftSizer);

	// ---- Right Pane: Selected Library Details & Tied Modules ----
	auto* rightPane = new wxPanel(splitter);
	auto* rightSizer = new wxBoxSizer(wxVERTICAL);

	libDetailHeader_ = new wxStaticText(rightPane, wxID_ANY, "Select or check a library on the left to inspect its tied modules.");
	libDetailHeader_->SetFont(libDetailHeader_->GetFont().Bold());
	rightSizer->Add(libDetailHeader_, 0, wxEXPAND | wxALL, 6);

	modulesRightScroll_ = new wxScrolledWindow(rightPane, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL | wxBORDER_THEME);
	modulesRightScroll_->SetScrollRate(0, 12);
	auto* modSizer = new wxBoxSizer(wxVERTICAL);

	if (catalog_.modules.empty()) {
		modSizer->Add(new wxStaticText(modulesRightScroll_, wxID_ANY,
			"No optional modules in modules/ yet (base skeleton + libraries will be used)."),
			0, wxALL, 8);
	}
	else {
		for (const auto& [id, mod] : catalog_.modules) {
			bool modX64Only = false;
			for (const auto& lid : mod.libraries) {
				if (const Engine::Library* dep = catalog_.library(lid); dep && dep->x64Only) {
					modX64Only = true;
					break;
				}
			}
			std::string lbl = "[" + mod.category + "] " + mod.name + (mod.required ? " (required)" : "");
			if (!mod.libraries.empty()) {
				lbl += "  {";
				for (size_t i = 0; i < mod.libraries.size(); ++i) {
					if (i > 0) lbl += ", ";
					lbl += mod.libraries[i];
				}
				lbl += "}";
			}
			if (modX64Only) lbl += " [x64 only]";
			for (size_t pos = 0; (pos = lbl.find('&', pos)) != std::string::npos; pos += 2)
				lbl.replace(pos, 1, "&&");
			auto* cb = new wxCheckBox(modulesRightScroll_, wxID_ANY, wxString::FromUTF8(lbl));
			std::string modTip = mod.description;
			if (modX64Only) {
				if (!modTip.empty()) modTip += "\n";
				modTip += "[x64 only] 32-bit (Win32) builds will compile without this module/library.";
			}
			cb->SetToolTip(wxString::FromUTF8(modTip));
			if (mod.required) cb->Enable(false);
			moduleChecks_[id] = cb;
			modSizer->Add(cb, 0, wxALL, 4);
			cb->Bind(wxEVT_CHECKBOX, [this, id](wxCommandEvent& evt) {
				if (evt.IsChecked()) {
					if (const Engine::Module* cur = catalog_.module(id); cur && !cur->group.empty()) {
						for (auto& [oid, ocb] : moduleChecks_) {
							if (oid == id) continue;
							if (const Engine::Module* omod = catalog_.module(oid); omod && omod->group == cur->group)
								ocb->SetValue(false);
						}
					}
				}
				syncLibraryChecksFromModules();
				refreshModulesSummary();
			});
		}
	}
	modulesRightScroll_->SetSizer(modSizer);
	rightSizer->Add(modulesRightScroll_, 1, wxEXPAND);
	rightPane->SetSizer(rightSizer);

	splitter->SplitVertically(leftPane, rightPane, FromDIP(330));
	sizer->Add(splitter, 1, wxEXPAND | wxALL, 8);

	// Toolbar handlers
	installedBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		readUiToConfig();
		std::string bundleRoot = libsRootPref_;
		if (useSharedRootCheck_ && useSharedRootCheck_->GetValue() && sharedRootCtrl_) {
			const std::string sr = trim(sharedRootCtrl_->GetValue().ToStdString());
			if (!sr.empty()) bundleRoot = sr;
		}
		std::map<std::string, bool> avail;
		for (const auto& [libId, lib] : catalog_.libraries) {
			Engine::DepSetting ds;
			ds.sharedRoot = bundleRoot;
			if (auto it = cfg_.deps.find(libId); it != cfg_.deps.end()) {
				ds.sourcePath = it->second.sourcePath;
				ds.envVar = it->second.envVar;
			}
			const Engine::DoctorEntry rep = Engine::VerifyLibrary(catalog_, libId, ds);
			avail[libId] = rep.found && rep.hasInclude && (lib.buildType == "header-only" || (lib.libs.empty() && lib.dlls.empty()) || rep.hasLib);
		}
		auto allDepsAvailable = [&](const Engine::Module& m) {
			for (const auto& lid : m.libraries) {
				if (!avail[lid]) return false;
				if (const Engine::Library* l = catalog_.library(lid)) {
					for (const auto& dep : l->deps) {
						if (!avail[dep]) return false;
					}
				}
			}
			return true;
		};
		std::set<std::string> usedGroups;
		for (const auto& [id, mod] : catalog_.modules) {
			if (!mod.group.empty() && mod.selectedByDefault && allDepsAvailable(mod))
				usedGroups.insert(mod.group);
		}
		for (auto& [id, cb] : moduleChecks_) {
			const Engine::Module* mod = catalog_.module(id);
			if (!mod) continue;
			if (mod->required) { cb->SetValue(true); continue; }
			if (!allDepsAvailable(*mod)) { cb->SetValue(false); continue; }
			if (!mod->group.empty()) {
				const bool keep = mod->selectedByDefault || !usedGroups.count(mod->group);
				if (keep) usedGroups.insert(mod->group);
				cb->SetValue(keep);
			}
			else {
				cb->SetValue(true);
			}
		}
		syncLibraryChecksFromModules();
		refreshLibraryInstallBadges();
		refreshModulesSummary();
	});

	selAllBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		std::set<std::string> usedGroups;
		for (const auto& [id, mod] : catalog_.modules) {
			if (!mod.group.empty() && mod.selectedByDefault) usedGroups.insert(mod.group);
		}
		for (auto& [id, cb] : moduleChecks_) {
			const Engine::Module* mod = catalog_.module(id);
			if (!mod) continue;
			if (mod->required) { cb->SetValue(true); continue; }
			if (!mod->group.empty()) {
				const bool keep = mod->selectedByDefault || !usedGroups.count(mod->group);
				if (keep) usedGroups.insert(mod->group);
				cb->SetValue(keep);
			}
			else {
				cb->SetValue(true);
			}
		}
		syncLibraryChecksFromModules();
		refreshModulesSummary();
	});
	deselAllBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		for (auto& [id, cb] : moduleChecks_) {
			const Engine::Module* mod = catalog_.module(id);
			cb->SetValue(mod && mod->required);
		}
		syncLibraryChecksFromModules();
		refreshModulesSummary();
	});
	defBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		for (auto& [id, cb] : moduleChecks_) {
			const Engine::Module* mod = catalog_.module(id);
			cb->SetValue(mod && (mod->selectedByDefault || mod->required));
		}
		syncLibraryChecksFromModules();
		refreshModulesSummary();
	});
	scanLibsBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		readUiToConfig();
		refreshLibraryInstallBadges();
	});
	modulesFilterCtrl_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
		applyModulesFilter();
	});
	showAllModulesCheck_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
		selectLibraryNode(selectedLibKey_);
	});

	moduleStatusCtrl_ = new wxTextCtrl(page, wxID_ANY, "", wxDefaultPosition, wxSize(-1, FromDIP(115)),
		wxTE_MULTILINE | wxTE_READONLY | wxHSCROLL);
	moduleStatusCtrl_->SetFont(wxFont(9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL));
	sizer->Add(moduleStatusCtrl_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
	page->SetSizer(sizer);

	refreshLibraryInstallBadges();
	selectLibraryNode("__core__");
	return page;
}

wxWindow* WizardFrame::createLanguagesPage(wxWindow* parent) {
	auto* page = new wxPanel(parent);
	auto* sizer = new wxBoxSizer(wxVERTICAL);

	auto* box = new wxStaticBoxSizer(wxVERTICAL, page, "Included Translations");
	const struct { const char* code; const char* name; } langs[] = {
		{ "en", "English (built-in fallback)" },
		{ "it", "Italian (it)" },
		{ "de", "German (de)" },
		{ "fr", "French (fr)" },
		{ "es", "Spanish (es)" },
		{ "pt", "Portuguese (pt)" },
		{ "ja", "Japanese (ja)" },
		{ "zh", "Chinese (zh)" },
	};
	auto* grid = new wxGridSizer(2, 6, 12);
	for (const auto& l : langs) {
		auto* cb = new wxCheckBox(page, wxID_ANY, l.name);
		if (std::string(l.code) == "en") { cb->SetValue(true); cb->Enable(false); }
		langChecks_[l.code] = cb;
		grid->Add(cb, 0);
	}
	box->Add(grid, 0, wxALL, 8);
	sizer->Add(box, 0, wxEXPAND | wxALL, 12);

	auto* extraRow = new wxBoxSizer(wxHORIZONTAL);
	extraRow->Add(new wxStaticText(page, wxID_ANY, "Extra language codes (comma-sep, e.g. nl, pl):"),
		0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
	extraLangsCtrl_ = new wxTextCtrl(page, wxID_ANY);
	extraRow->Add(extraLangsCtrl_, 1, wxEXPAND);
	sizer->Add(extraRow, 0, wxEXPAND | wxLEFT | wxRIGHT, 12);

	page->SetSizer(sizer);
	return page;
}

wxWindow* WizardFrame::createThemesPage(wxWindow* parent) {
	auto* page = new wxPanel(parent);
	auto* sizer = new wxBoxSizer(wxVERTICAL);

	auto* grid = new wxFlexGridSizer(2, 8, 12);
	grid->AddGrowableCol(1, 1);

	grid->Add(new wxStaticText(page, wxID_ANY, "Default theme:"), 0, wxALIGN_CENTER_VERTICAL);
	themeChoice_ = new wxChoice(page, wxID_ANY);
	themeChoice_->Append("system");
	themeChoice_->Append("light");
	themeChoice_->Append("dark");
	themeChoice_->SetSelection(0);
	grid->Add(themeChoice_, 0, wxEXPAND);

	grid->Add(new wxStaticText(page, wxID_ANY, "Accent color (#RRGGBB):"), 0, wxALIGN_CENTER_VERTICAL);
	auto* colorRow = new wxBoxSizer(wxHORIZONTAL);
	accentCtrl_ = new wxTextCtrl(page, wxID_ANY, "#2563EB");
	auto* pickBtn = new wxButton(page, wxID_ANY, "Pick...");
	colorRow->Add(accentCtrl_, 1, wxEXPAND | wxRIGHT, 6);
	colorRow->Add(pickBtn, 0);
	grid->Add(colorRow, 1, wxEXPAND);

	sizer->Add(grid, 0, wxEXPAND | wxALL, 12);

	auto* prevBox = new wxStaticBoxSizer(wxVERTICAL, page, "Live Preview");
	themePreviewPanel_ = new wxPanel(page, wxID_ANY, wxDefaultPosition, wxSize(-1, 140), wxBORDER_SIMPLE);
	auto* pSizer = new wxBoxSizer(wxVERTICAL);
	themePreviewLabel_ = new wxStaticText(themePreviewPanel_, wxID_ANY, "Sample Window Header / Accent");
	pSizer->Add(themePreviewLabel_, 0, wxALL, 16);
	themePreviewPanel_->SetSizer(pSizer);
	prevBox->Add(themePreviewPanel_, 1, wxEXPAND | wxALL, 8);
	sizer->Add(prevBox, 0, wxEXPAND | wxLEFT | wxRIGHT, 12);

	themeChoice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { refreshThemePreview(); });
	accentCtrl_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { refreshThemePreview(); });
	pickBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		wxColourData data;
		wxColour cur;
		if (cur.Set(accentCtrl_->GetValue())) data.SetColour(cur);
		wxColourDialog dlg(this, &data);
		if (dlg.ShowModal() == wxID_OK) {
			accentCtrl_->SetValue(dlg.GetColourData().GetColour().GetAsString(wxC2S_HTML_SYNTAX));
		}
	});

	page->SetSizer(sizer);
	return page;
}

wxWindow* WizardFrame::createLicensePage(wxWindow* parent) {
	auto* page = new wxPanel(parent);
	auto* sizer = new wxBoxSizer(wxVERTICAL);

	auto* grid = new wxFlexGridSizer(2, 8, 12);
	grid->AddGrowableCol(1, 1);

	grid->Add(new wxStaticText(page, wxID_ANY, "Application license:"), 0, wxALIGN_CENTER_VERTICAL);
	licenseChoice_ = new wxChoice(page, wxID_ANY);
	for (const auto& opt : Engine::AppLicenseOptions()) {
		licenseChoice_->Append(wxString::FromUTF8(opt.name + " (" + opt.spdx + ")"));
	}
	licenseChoice_->SetSelection(0);
	grid->Add(licenseChoice_, 1, wxEXPAND);

	grid->Add(new wxStaticText(page, wxID_ANY, "Copyright year:"), 0, wxALIGN_CENTER_VERTICAL);
	yearCtrl_ = new wxTextCtrl(page, wxID_ANY, "2026");
	grid->Add(yearCtrl_, 1, wxEXPAND);

	sizer->Add(grid, 0, wxEXPAND | wxALL, 12);
	sizer->Add(new wxStaticText(page, wxID_ANY, "Compatibility & generated LICENSE.md check:"),
		0, wxLEFT | wxRIGHT, 12);

	licenseStatusCtrl_ = new wxTextCtrl(page, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
		wxTE_MULTILINE | wxTE_READONLY);
	sizer->Add(licenseStatusCtrl_, 1, wxEXPAND | wxALL, 12);

	licenseChoice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { refreshLicenseSummary(); });
	page->SetSizer(sizer);
	return page;
}

wxWindow* WizardFrame::createDependenciesPage(wxWindow* parent) {
	auto* page = new wxPanel(parent);
	auto* sizer = new wxBoxSizer(wxVERTICAL);

	auto* locBox = new wxStaticBoxSizer(wxHORIZONTAL, page, "Shared / Bundle Root (points wxAppCreator at one folder containing all libs, or fallback for <project>\\dependencies\\)");
	useSharedRootCheck_ = new wxCheckBox(page, wxID_ANY, "Use bundle / shared root:");
	sharedRootCtrl_ = new wxTextCtrl(page, wxID_ANY, "");
	sharedRootCtrl_->Enable(false);
	browseSharedBtn_ = new wxButton(page, wxID_ANY, "Browse & Scan...");
	browseSharedBtn_->Enable(false);
	scanBundleBtn_ = new wxButton(page, wxID_ANY, "Scan Folder");
	scanBundleBtn_->Enable(false);
	locBox->Add(useSharedRootCheck_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
	locBox->Add(sharedRootCtrl_, 1, wxEXPAND | wxRIGHT, 6);
	locBox->Add(browseSharedBtn_, 0, wxRIGHT, 6);
	locBox->Add(scanBundleBtn_, 0);
	sizer->Add(locBox, 0, wxEXPAND | wxALL, 8);

	useSharedRootCheck_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
		const bool on = useSharedRootCheck_->GetValue();
		sharedRootCtrl_->Enable(on);
		if (browseSharedBtn_) browseSharedBtn_->Enable(on);
		if (scanBundleBtn_) scanBundleBtn_->Enable(on);
		refreshLibraryInstallBadges();
	});
	browseSharedBtn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		wxDirDialog dlg(this, "Select single dependencies bundle folder (e.g. lib_dependencies)", sharedRootCtrl_->GetValue());
		if (dlg.ShowModal() == wxID_OK) {
			useSharedRootCheck_->SetValue(true);
			sharedRootCtrl_->Enable(true);
			if (browseSharedBtn_) browseSharedBtn_->Enable(true);
			if (scanBundleBtn_) scanBundleBtn_->Enable(true);
			sharedRootCtrl_->SetValue(dlg.GetPath());
			scanBundleAndApply(dlg.GetPath().ToStdString(), true);
		}
	});
	scanBundleBtn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		scanBundleAndApply(trim(sharedRootCtrl_->GetValue().ToStdString()), true);
	});

	auto* scroll = new wxScrolledWindow(page, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxHSCROLL | wxVSCROLL);
	scroll->SetScrollRate(10, 10);
	auto* grid = new wxFlexGridSizer(8, 6, 8);
	grid->AddGrowableCol(4, 1);
	grid->AddGrowableCol(6, 1);
	grid->AddGrowableCol(7, 2);

	grid->Add(new wxStaticText(scroll, wxID_ANY, "Library"));
	grid->Add(new wxStaticText(scroll, wxID_ANY, "Check"));
	grid->Add(new wxStaticText(scroll, wxID_ANY, "Mode"));
	grid->Add(new wxStaticText(scroll, wxID_ANY, "Link"));
	grid->Add(new wxStaticText(scroll, wxID_ANY, "Env Var"));
	grid->Add(new wxStaticText(scroll, wxID_ANY, "Scope"));
	grid->Add(new wxStaticText(scroll, wxID_ANY, "Dest Folder"));
	grid->Add(new wxStaticText(scroll, wxID_ANY, "Source Path (optional override)"));

	for (const auto& [id, lib] : catalog_.libraries) {
		DepRowControls row;
		row.libId = id;
		grid->Add(new wxStaticText(scroll, wxID_ANY, wxString::FromUTF8(lib.name + " " + lib.version)),
			0, wxALIGN_CENTER_VERTICAL);

		row.checkBtn = new wxButton(scroll, wxID_ANY, "Check", wxDefaultPosition, wxSize(62, -1));
		grid->Add(row.checkBtn, 0, wxALIGN_CENTER_VERTICAL);

		row.modeChoice = new wxChoice(scroll, wxID_ANY);
		for (auto m : lib.modes) row.modeChoice->Append(Engine::ToString(m));
		if (row.modeChoice->GetCount() > 0) row.modeChoice->SetSelection(0);
		grid->Add(row.modeChoice, 0, wxEXPAND);

		row.linkChoice = new wxChoice(scroll, wxID_ANY);
		row.linkChoice->Append("default");
		row.linkChoice->Append("dynamic");
		row.linkChoice->Append("static");
		const int lidx = row.linkChoice->FindString(wxString::FromUTF8(lib.defaultLink));
		row.linkChoice->SetSelection(lidx != wxNOT_FOUND ? lidx : 0);
		grid->Add(row.linkChoice, 0, wxEXPAND);

		row.envCtrl = new wxTextCtrl(scroll, wxID_ANY, wxString::FromUTF8(lib.envVar), wxDefaultPosition, wxSize(145, -1));
		grid->Add(row.envCtrl, 1, wxEXPAND);

		row.scopeChoice = new wxChoice(scroll, wxID_ANY);
		row.scopeChoice->Append("User");
		row.scopeChoice->Append("Machine (Admin)");
		row.scopeChoice->SetSelection(0);
		grid->Add(row.scopeChoice, 0, wxEXPAND);

		row.folderCtrl = new wxTextCtrl(scroll, wxID_ANY, wxString::FromUTF8(lib.folder), wxDefaultPosition, wxSize(130, -1));
		grid->Add(row.folderCtrl, 1, wxEXPAND);

		auto* srcBox = new wxBoxSizer(wxHORIZONTAL);
		row.srcPathCtrl = new wxTextCtrl(scroll, wxID_ANY, "", wxDefaultPosition, wxSize(220, -1));
		row.browseSrcBtn = new wxButton(scroll, wxID_ANY, "...", wxDefaultPosition, wxSize(32, -1));
		srcBox->Add(row.srcPathCtrl, 1, wxEXPAND | wxRIGHT, 4);
		srcBox->Add(row.browseSrcBtn, 0);
		grid->Add(srcBox, 1, wxEXPAND);

		const size_t rowIndex = depRows_.size();
		row.browseSrcBtn->Bind(wxEVT_BUTTON, [this, rowIndex](wxCommandEvent&) {
			auto& r = depRows_[rowIndex];
			wxDirDialog dlg(this, "Select library folder for " + wxString::FromUTF8(r.libId), r.srcPathCtrl->GetValue());
			if (dlg.ShowModal() == wxID_OK) r.srcPathCtrl->SetValue(dlg.GetPath());
		});
		row.checkBtn->Bind(wxEVT_BUTTON, [this, rowIndex](wxCommandEvent&) {
			readUiToConfig();
			const auto& r = depRows_[rowIndex];
			Engine::DepSetting ds;
			if (auto it = cfg_.deps.find(r.libId); it != cfg_.deps.end()) ds = it->second;
			const Engine::DoctorEntry doc = Engine::VerifyLibrary(catalog_, r.libId, ds);
			std::ostringstream ss;
			ss << "Library: " << r.libId << "\n"
			   << "Env Var: " << (doc.envVar.empty() ? "-" : doc.envVar) << "\n"
			   << "Path   : " << (doc.value.empty() ? "(not set)" : doc.value) << "\n"
			   << "Status : " << doc.detail;
			wxMessageBox(wxString::FromUTF8(ss.str()), "Check Library: " + wxString::FromUTF8(r.libId),
				wxOK | (doc.found && doc.hasInclude && doc.hasLib ? wxICON_INFORMATION : wxICON_WARNING), this);
		});

		row.scopeChoice->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { refreshDepsWarning(); });
		row.linkChoice->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { refreshDepsWarning(); });
		row.modeChoice->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { refreshDepsWarning(); });
		depRows_.push_back(row);
	}
	scroll->SetSizer(grid);
	scroll->FitInside();
	sizer->Add(scroll, 1, wxEXPAND | wxLEFT | wxRIGHT, 8);

	auto* botRow = new wxBoxSizer(wxHORIZONTAL);
	depsAdminWarn_ = new wxStaticText(page, wxID_ANY, "");
	depsAdminWarn_->SetForegroundColour(wxColour(180, 40, 20));
	auto* doctorBtn = new wxButton(page, wxID_ANY, "Dependency Doctor...");
	botRow->Add(depsAdminWarn_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
	botRow->Add(doctorBtn, 0);
	sizer->Add(botRow, 0, wxEXPAND | wxALL, 8);

	doctorBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { onDoctor(); });

	page->SetSizer(sizer);
	return page;
}

wxWindow* WizardFrame::createGitInstallerPage(wxWindow* parent) {
	auto* page = new wxPanel(parent);
	auto* sizer = new wxBoxSizer(wxVERTICAL);

	auto* instBox = new wxStaticBoxSizer(wxVERTICAL, page, "Inno Setup Installer");
	installerCheck_ = new wxCheckBox(page, wxID_ANY, "Include installer/ scripts");
	instBox->Add(installerCheck_, 0, wxALL, 6);

	auto* igrid = new wxFlexGridSizer(2, 6, 10);
	igrid->AddGrowableCol(1, 1);
	igrid->Add(new wxStaticText(page, wxID_ANY, "Kit env var:"), 0, wxALIGN_CENTER_VERTICAL);
	installerEnvCtrl_ = new wxTextCtrl(page, wxID_ANY);
	igrid->Add(installerEnvCtrl_, 1, wxEXPAND);
	igrid->Add(new wxStaticText(page, wxID_ANY, "Kit folder name:"), 0, wxALIGN_CENTER_VERTICAL);
	installerFolderCtrl_ = new wxTextCtrl(page, wxID_ANY);
	igrid->Add(installerFolderCtrl_, 1, wxEXPAND);
	instBox->Add(igrid, 0, wxEXPAND | wxALL, 6);
	sizer->Add(instBox, 0, wxEXPAND | wxALL, 12);

	auto* gitBox = new wxStaticBoxSizer(wxVERTICAL, page, "Git");
	auto* ggrid = new wxFlexGridSizer(2, 6, 10);
	ggrid->AddGrowableCol(1, 1);
	ggrid->Add(new wxStaticText(page, wxID_ANY, "Default branch:"), 0, wxALIGN_CENTER_VERTICAL);
	branchCtrl_ = new wxTextCtrl(page, wxID_ANY);
	ggrid->Add(branchCtrl_, 1, wxEXPAND);
	ggrid->Add(new wxStaticText(page, wxID_ANY, "Extra .gitignore (comma-sep):"), 0, wxALIGN_CENTER_VERTICAL);
	gitignoreCtrl_ = new wxTextCtrl(page, wxID_ANY);
	ggrid->Add(gitignoreCtrl_, 1, wxEXPAND);
	gitBox->Add(ggrid, 0, wxEXPAND | wxALL, 6);
	sizer->Add(gitBox, 0, wxEXPAND | wxLEFT | wxRIGHT, 12);

	auto* demoBox = new wxStaticBoxSizer(wxVERTICAL, page, "Companion Demo Project");
	demoProjectCheck_ = new wxCheckBox(page, wxID_ANY,
		"Include libsDemo companion project (src_demo/ - non-strict, builds even if optional libs are missing)");
	demoBox->Add(demoProjectCheck_, 0, wxALL, 6);
	sizer->Add(demoBox, 0, wxEXPAND | wxALL, 12);

	page->SetSizer(sizer);
	return page;
}

wxWindow* WizardFrame::createPreviewPage(wxWindow* parent) {
	auto* page = new wxPanel(parent);
	auto* sizer = new wxBoxSizer(wxVERTICAL);

	auto* btnRow = new wxBoxSizer(wxHORIZONTAL);
	auto* dryBtn = new wxButton(page, wxID_ANY, "Dry Run (Preview Files)");
	auto* genBtn = new wxButton(page, wxID_ANY, "Generate Project");
	btnRow->Add(dryBtn, 0, wxRIGHT, 8);
	btnRow->Add(genBtn, 0);
	sizer->Add(btnRow, 0, wxALL, 12);

	previewCtrl_ = new wxTextCtrl(page, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
		wxTE_MULTILINE | wxTE_READONLY | wxHSCROLL);
	previewCtrl_->SetFont(wxFont(9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL));
	sizer->Add(previewCtrl_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
	page->SetSizer(sizer);

	dryBtn->Bind(wxEVT_BUTTON, &WizardFrame::onDryRun, this);
	genBtn->Bind(wxEVT_BUTTON, &WizardFrame::onGenerate, this);
	return page;
}

void WizardFrame::loadConfigToUi() {
	clearAllFieldErrors();
	if (!cfg_.libsRoot.empty()) {
		libsRootPref_ = cfg_.libsRoot;
		if (doctorPanel_) doctorPanel_->setLibsRoot(libsRootPref_);
	}
	if (!cfg_.prebuildsRoot.empty()) {
		prebuildsRootPref_ = cfg_.prebuildsRoot;
		if (doctorPanel_) doctorPanel_->setPrebuildsRoot(prebuildsRootPref_);
	}
	appNameCtrl_->ChangeValue(wxString::FromUTF8(cfg_.appName));
	idCtrl_->ChangeValue(wxString::FromUTF8(cfg_.identifier));
	destCtrl_->ChangeValue(wxString::FromUTF8(cfg_.destination));
	authorCtrl_->ChangeValue(wxString::FromUTF8(cfg_.author));
	holderCtrl_->ChangeValue(wxString::FromUTF8(cfg_.holder));
	contactCtrl_->ChangeValue(wxString::FromUTF8(cfg_.contact));
	if (websiteCtrl_) websiteCtrl_->ChangeValue(wxString::FromUTF8(cfg_.website));
	if (issuesCtrl_) issuesCtrl_->ChangeValue(wxString::FromUTF8(cfg_.issues));
	if (devPageCtrl_) devPageCtrl_->ChangeValue(wxString::FromUTF8(cfg_.developerPage));
	descCtrl_->ChangeValue(wxString::FromUTF8(cfg_.description));
	iconTopCtrl_->ChangeValue(wxString::FromUTF8(cfg_.iconTop));
	iconBottomCtrl_->ChangeValue(wxString::FromUTF8(cfg_.iconBottom));

	for (auto& [k, cb] : osChecks_) {
		cb->SetValue(std::find(cfg_.targetOS.begin(), cfg_.targetOS.end(), k) != cfg_.targetOS.end());
	}
	for (auto& [k, cb] : ideChecks_) {
		cb->SetValue(std::find(cfg_.ides.begin(), cfg_.ides.end(), k) != cfg_.ides.end());
	}

	const auto& allBuilds = Engine::AllBuildTargets();
	for (size_t i = 0; i < allBuilds.size() && i < buildChecks_.size(); ++i) {
		bool checked = cfg_.builds.empty();
		for (const auto& b : cfg_.builds) {
			if (b.config == allBuilds[i].config && b.platform == allBuilds[i].platform) {
				checked = true;
				break;
			}
		}
		buildChecks_[i]->SetValue(checked);
	}

	for (auto& [id, cb] : moduleChecks_) {
		const Engine::Module* mod = catalog_.module(id);
		bool on = mod && mod->required;
		for (const auto& m : cfg_.modules) {
			if (m == id) { on = true; break; }
		}
		cb->SetValue(on);
	}

	// Languages
	std::string extraLangs;
	for (auto& [code, cb] : langChecks_) {
		if (code == "en") { cb->SetValue(true); continue; }
		cb->SetValue(false);
	}
	for (const auto& l : cfg_.languages) {
		if (auto it = langChecks_.find(l); it != langChecks_.end()) {
			it->second->SetValue(true);
		}
		else {
			if (!extraLangs.empty()) extraLangs += ", ";
			extraLangs += l;
		}
	}
	extraLangsCtrl_->ChangeValue(wxString::FromUTF8(extraLangs));

	// Themes
	const int tidx = themeChoice_->FindString(wxString::FromUTF8(cfg_.theme));
	themeChoice_->SetSelection(tidx != wxNOT_FOUND ? tidx : 0);
	accentCtrl_->ChangeValue(wxString::FromUTF8(cfg_.accentHex));

	// Licence
	const auto& licOpts = Engine::AppLicenseOptions();
	int lidx = 0;
	for (size_t i = 0; i < licOpts.size(); ++i) {
		if (licOpts[i].spdx == cfg_.licenseSpdx) { lidx = static_cast<int>(i); break; }
	}
	licenseChoice_->SetSelection(lidx);
	yearCtrl_->ChangeValue(wxString::FromUTF8(cfg_.year.empty() ? "2026" : cfg_.year));

	std::string sharedRoot;
	for (auto& row : depRows_) {
		const Engine::Library* lib = catalog_.library(row.libId);
		Engine::DepSetting ds;
		if (auto it = cfg_.deps.find(row.libId); it != cfg_.deps.end()) {
			ds = it->second;
		}
		else if (lib && !lib->modes.empty()) {
			ds.mode = lib->modes[0];
		}
		const wxString modeStr(Engine::ToString(ds.mode));
		const int idx = row.modeChoice->FindString(modeStr);
		if (idx != wxNOT_FOUND) row.modeChoice->SetSelection(idx);
		const std::string lm = ds.linkMode.empty() && lib ? lib->defaultLink : ds.linkMode;
		const int linkIdx = row.linkChoice->FindString(wxString::FromUTF8(lm));
		row.linkChoice->SetSelection(linkIdx != wxNOT_FOUND ? linkIdx : 0);
		row.envCtrl->ChangeValue(wxString::FromUTF8(ds.envVar.empty() && lib ? lib->envVar : ds.envVar));
		row.scopeChoice->SetSelection(ds.machineScope ? 1 : 0);
		row.folderCtrl->ChangeValue(wxString::FromUTF8(ds.folder.empty() && lib ? lib->folder : ds.folder));
		row.srcPathCtrl->ChangeValue(wxString::FromUTF8(ds.sourcePath));
		if (!ds.sharedRoot.empty()) sharedRoot = ds.sharedRoot;
	}
	useSharedRootCheck_->SetValue(!sharedRoot.empty());
	sharedRootCtrl_->Enable(!sharedRoot.empty());
	if (browseSharedBtn_) browseSharedBtn_->Enable(!sharedRoot.empty());
	if (scanBundleBtn_) scanBundleBtn_->Enable(!sharedRoot.empty());
	sharedRootCtrl_->ChangeValue(wxString::FromUTF8(sharedRoot));

	installerCheck_->SetValue(cfg_.includeInstaller);
	if (demoProjectCheck_) demoProjectCheck_->SetValue(cfg_.includeDemoProject);
	installerEnvCtrl_->ChangeValue(wxString::FromUTF8(
		cfg_.installerEnvVar.empty() ? "WXAPPTEMPLATE_KIT" : cfg_.installerEnvVar));
	installerFolderCtrl_->ChangeValue(wxString::FromUTF8(
		cfg_.installerKitFolder.empty() ? "wxAppTemplateKit" : cfg_.installerKitFolder));
	branchCtrl_->ChangeValue(wxString::FromUTF8(cfg_.branch.empty() ? "main" : cfg_.branch));

	std::string gi;
	for (size_t i = 0; i < cfg_.extraGitignore.size(); ++i) {
		if (i > 0) gi += ", ";
		gi += cfg_.extraGitignore[i];
	}
	gitignoreCtrl_->ChangeValue(wxString::FromUTF8(gi));

	// Refresh summaries ONLY after all UI controls have been populated!
	refreshThemePreview();
	refreshDepsWarning();
	syncLibraryChecksFromModules();
	refreshLibraryInstallBadges();
	refreshModulesSummary();
	refreshLicenseSummary();
}

void WizardFrame::readUiToConfig() {
	if (appNameCtrl_) cfg_.appName = trim(appNameCtrl_->GetValue().ToStdString());
	if (idCtrl_) cfg_.identifier = trim(idCtrl_->GetValue().ToStdString());
	if (destCtrl_) cfg_.destination = trim(destCtrl_->GetValue().ToStdString());
	cfg_.libsRoot = doctorPanel_ ? doctorPanel_->libsRoot() : libsRootPref_;
	cfg_.prebuildsRoot = doctorPanel_ ? doctorPanel_->prebuildsRoot() : prebuildsRootPref_;
	if (authorCtrl_) cfg_.author = authorCtrl_->GetValue().ToStdString();
	if (holderCtrl_) cfg_.holder = holderCtrl_->GetValue().ToStdString();
	if (contactCtrl_) cfg_.contact = contactCtrl_->GetValue().ToStdString();
	if (websiteCtrl_) cfg_.website = websiteCtrl_->GetValue().ToStdString();
	if (issuesCtrl_) cfg_.issues = issuesCtrl_->GetValue().ToStdString();
	if (devPageCtrl_) cfg_.developerPage = devPageCtrl_->GetValue().ToStdString();
	if (descCtrl_) cfg_.description = descCtrl_->GetValue().ToStdString();
	if (iconTopCtrl_) cfg_.iconTop = iconTopCtrl_->GetValue().ToStdString();
	if (iconBottomCtrl_) cfg_.iconBottom = iconBottomCtrl_->GetValue().ToStdString();

	if (!osChecks_.empty()) {
		cfg_.targetOS.clear();
		for (const auto& [k, cb] : osChecks_) {
			if (cb && cb->GetValue()) cfg_.targetOS.push_back(k);
		}
	}
	if (!ideChecks_.empty()) {
		cfg_.ides.clear();
		for (const auto& [k, cb] : ideChecks_) {
			if (cb && cb->GetValue()) cfg_.ides.push_back(k);
		}
	}

	if (!buildChecks_.empty()) {
		cfg_.builds.clear();
		const auto& allBuilds = Engine::AllBuildTargets();
		for (size_t i = 0; i < allBuilds.size() && i < buildChecks_.size(); ++i) {
			if (buildChecks_[i] && buildChecks_[i]->GetValue()) cfg_.builds.push_back(allBuilds[i]);
		}
	}

	if (!moduleChecks_.empty()) {
		cfg_.modules.clear();
		for (const auto& [id, cb] : moduleChecks_) {
			if (cb && cb->GetValue()) cfg_.modules.push_back(id);
		}
	}

	if (!langChecks_.empty() || extraLangsCtrl_) {
		cfg_.languages.clear();
		for (const auto& [code, cb] : langChecks_) {
			if (cb && cb->GetValue()) cfg_.languages.push_back(code);
		}
		if (extraLangsCtrl_) {
			std::istringstream lss(extraLangsCtrl_->GetValue().ToStdString());
			std::string item;
			while (std::getline(lss, item, ',')) {
				const std::string t = trim(item);
				if (!t.empty()) cfg_.languages.push_back(t);
			}
		}
	}

	if (themeChoice_) cfg_.theme = themeChoice_->GetStringSelection().ToStdString();
	if (accentCtrl_) cfg_.accentHex = trim(accentCtrl_->GetValue().ToStdString());

	if (licenseChoice_) {
		const auto& licOpts = Engine::AppLicenseOptions();
		const int lsel = licenseChoice_->GetSelection();
		if (lsel >= 0 && lsel < static_cast<int>(licOpts.size())) {
			cfg_.licenseSpdx = licOpts[static_cast<size_t>(lsel)].spdx;
		}
	}
	if (yearCtrl_) cfg_.year = trim(yearCtrl_->GetValue().ToStdString());

	if (!depRows_.empty()) {
		const std::string sharedRoot = (useSharedRootCheck_ && useSharedRootCheck_->GetValue() && sharedRootCtrl_)
			? trim(sharedRootCtrl_->GetValue().ToStdString()) : "";
		cfg_.deps.clear();
		for (const auto& row : depRows_) {
			Engine::DepSetting ds;
			if (row.modeChoice) {
				const std::string modeStr = row.modeChoice->GetStringSelection().ToStdString();
				Engine::ParseProvideMode(modeStr, ds.mode);
			}
			if (row.envCtrl) ds.envVar = trim(row.envCtrl->GetValue().ToStdString());
			if (row.scopeChoice) ds.machineScope = (row.scopeChoice->GetSelection() == 1);
			if (row.folderCtrl) ds.folder = trim(row.folderCtrl->GetValue().ToStdString());
			ds.sharedRoot = sharedRoot;
			if (row.linkChoice) ds.linkMode = row.linkChoice->GetStringSelection().ToStdString();
			if (row.srcPathCtrl) ds.sourcePath = trim(row.srcPathCtrl->GetValue().ToStdString());
			cfg_.deps[row.libId] = ds;
		}
	}

	if (installerCheck_) cfg_.includeInstaller = installerCheck_->GetValue();
	if (demoProjectCheck_) cfg_.includeDemoProject = demoProjectCheck_->GetValue();
	if (installerEnvCtrl_) cfg_.installerEnvVar = installerEnvCtrl_->GetValue().ToStdString();
	if (installerFolderCtrl_) cfg_.installerKitFolder = installerFolderCtrl_->GetValue().ToStdString();
	if (branchCtrl_) cfg_.branch = branchCtrl_->GetValue().ToStdString();

	if (gitignoreCtrl_) {
		cfg_.extraGitignore.clear();
		std::istringstream ss(gitignoreCtrl_->GetValue().ToStdString());
		std::string item;
		while (std::getline(ss, item, ',')) {
			const std::string t = trim(item);
			if (!t.empty()) cfg_.extraGitignore.push_back(t);
		}
	}
}

void WizardFrame::refreshDepsWarning() {
	bool anyMachine = false;
	bool staticPodofo = false;
	for (const auto& row : depRows_) {
		if (row.scopeChoice->GetSelection() == 1) anyMachine = true;
		if (row.libId == "podofo" && row.linkChoice->GetStringSelection() == "static") staticPodofo = true;
	}
	std::string msg;
	if (anyMachine) msg += "Machine-wide env vars require Administrator. ";
	if (staticPodofo) msg += "WARNING: Static PoDoFo (LGPL) cannot be commercialized; use dynamic (DLL).";
	depsAdminWarn_->SetLabel(wxString::FromUTF8(msg));
}

void WizardFrame::scanBundleAndApply(const std::string& folder, bool showSummary) {
	if (folder.empty() || !fs::is_directory(folder)) {
		if (showSummary) {
			wxMessageBox("Select an existing bundle directory first (e.g. lib_dependencies).",
				"Scan Dependencies Folder", wxOK | wxICON_WARNING, this);
		}
		return;
	}
	readUiToConfig();
	const Engine::ScanBundleReport rep = Engine::ScanDependenciesRoot(catalog_, cfg_, folder);
	for (auto& row : depRows_) {
		const auto it = cfg_.deps.find(row.libId);
		if (it == cfg_.deps.end()) continue;
		row.folderCtrl->ChangeValue(wxString::FromUTF8(it->second.folder));
		row.srcPathCtrl->ChangeValue(wxString::FromUTF8(it->second.sourcePath));
	}
	SetStatusText(wxString::Format("Scanned %s: %zu found, %zu missing",
		wxString::FromUTF8(folder), rep.foundLibs.size(), rep.missingLibs.size()), 0);
	refreshLibraryInstallBadges();
	if (showSummary) {
		std::ostringstream ss;
		ss << "Bundle root: " << rep.root << "\n\n"
		   << "Found (" << rep.foundLibs.size() << "):\n";
		for (const auto& id : rep.foundLibs) {
			ss << "  + " << id << " -> " << cfg_.deps[id].sourcePath << "\n";
		}
		if (!rep.missingLibs.empty()) {
			ss << "\nNot in folder (" << rep.missingLibs.size() << " — will fall back to env vars if set):\n";
			for (const auto& id : rep.missingLibs) ss << "  - " << id << "\n";
		}
		wxMessageBox(wxString::FromUTF8(ss.str()), "Scan Dependencies Folder",
			wxOK | (rep.foundLibs.empty() ? wxICON_WARNING : wxICON_INFORMATION), this);
	}
}

static fs::path uiPrefsPath() {
	const std::string exe = wxStandardPaths::Get().GetExecutablePath().ToStdString();
	return fs::path(exe).parent_path() / "wxAppCreator.cfg";
}

void WizardFrame::loadUiPrefs() {
	std::ifstream f(uiPrefsPath());
	if (!f) return;
	std::string line;
	while (std::getline(f, line)) {
		const size_t eq = line.find('=');
		if (eq == std::string::npos) continue;
		const std::string k = trim(line.substr(0, eq));
		const std::string v = trim(line.substr(eq + 1));
		if (k == "theme" && (v == "system" || v == "light" || v == "dark")) uiTheme_ = v;
		else if (k == "accent" && !v.empty()) uiAccentHex_ = v;
		else if (k == "libs_root" && !v.empty()) libsRootPref_ = v;
		else if (k == "prebuilds_root" && !v.empty()) prebuildsRootPref_ = v;
		else if (k == "deps_toolchain" && !v.empty()) depsToolchainPref_ = v;
	}
}

void WizardFrame::saveUiPrefs() const {
	std::ofstream f(uiPrefsPath(), std::ios::trunc);
	if (!f) return;
	f << "theme=" << uiTheme_ << "\naccent=" << uiAccentHex_ << "\n";
	if (!libsRootPref_.empty()) f << "libs_root=" << libsRootPref_ << "\n";
	if (!prebuildsRootPref_.empty()) f << "prebuilds_root=" << prebuildsRootPref_ << "\n";
	if (!depsToolchainPref_.empty() && depsToolchainPref_ != "msvc") f << "deps_toolchain=" << depsToolchainPref_ << "\n";
}

void WizardFrame::restartApp() {
	saveUiPrefs();
	const wxString exe = wxStandardPaths::Get().GetExecutablePath();
	wxExecute("\"" + exe + "\"", wxEXEC_ASYNC);
	Close(true);
}

void WizardFrame::restartAsAdmin() {
	saveUiPrefs();
#ifdef _WIN32
	const std::wstring exe = wxStandardPaths::Get().GetExecutablePath().ToStdWstring();
	const HINSTANCE rc = ShellExecuteW(reinterpret_cast<HWND>(GetHWND()), L"runas", exe.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
	if (reinterpret_cast<INT_PTR>(rc) > 32) {
		Close(true);
	}
#else
	restartApp();
#endif
}

void WizardFrame::reloadCatalogFromDisk() {
	catalog_ = Engine::LoadCatalog(root_);
	if (doctorPanel_) doctorPanel_->setCatalog(catalog_);
	refreshLibraryInstallBadges();
	wxMessageBox(
		"Catalog reloaded (" + wxString::Format("%zu", catalog_.libraries.size()) + " libraries, "
		+ wxString::Format("%zu", catalog_.modules.size()) + " modules).\n"
		"Note: Restart wxAppCreator if you also added a new module checkbox to App Creator -> Modules.",
		"Catalog Reloaded", wxOK | wxICON_INFORMATION, this);
}

void WizardFrame::applyUiTheme() {
	bool dark = false;
	if (uiTheme_ == "dark") dark = true;
	else if (uiTheme_ == "system") dark = wxSystemSettings::GetAppearance().IsDark();

	wxColour accent(56, 189, 248);
	accent.Set(wxString::FromUTF8(uiAccentHex_));

	if (accentStrip_) {
		accentStrip_->SetBackgroundColour(accent);
		accentStrip_->Refresh(true);
		accentStrip_->Update();
	}

#if wxCHECK_VERSION(3, 3, 0)
	// wxWidgets 3.3+ handles native dark menus, scrollbars, buttons, and inputs when SetAppearance() is set at startup.
	if (IsShown()) {
		const auto appMode = uiTheme_ == "dark" ? wxApp::Appearance::Dark
			: (uiTheme_ == "light" ? wxApp::Appearance::Light : wxApp::Appearance::System);
		if (wxTheApp && wxTheApp->SetAppearance(appMode) == wxApp::AppearanceResult::CannotChange) {
			if (wxMessageBox("Switching native dark/light controls requires restarting wxAppCreator.\nRestart now?",
					"Theme", wxYES_NO | wxICON_QUESTION, this) == wxYES) {
				restartApp();
				return;
			}
		}
	}
#else
	// Fallback manual palette for wx < 3.3 (e.g. Linux wxGTK 3.2)
	const auto mix = [](unsigned char a, unsigned char b, int pct) {
		return static_cast<unsigned char>((a * (100 - pct) + b * pct) / 100);
	};
	const wxColour baseWin = dark ? wxColour(22, 26, 34) : wxColour(241, 244, 249);
	const wxColour baseCtrl = dark ? wxColour(32, 38, 50) : wxColour(255, 255, 255);
	const wxColour winBg(mix(baseWin.Red(), accent.Red(), 6), mix(baseWin.Green(), accent.Green(), 6), mix(baseWin.Blue(), accent.Blue(), 6));
	const wxColour ctrlBg(mix(baseCtrl.Red(), accent.Red(), 4), mix(baseCtrl.Green(), accent.Green(), 4), mix(baseCtrl.Blue(), accent.Blue(), 4));
	const wxColour fg = dark ? wxColour(232, 236, 242) : wxColour(18, 22, 29);

	auto paint = [&](auto& self, wxWindow* w) -> void {
		if (!w || w == themePreviewPanel_ || w == accentStrip_) return;
		const bool isInput = dynamic_cast<wxTextCtrl*>(w) || dynamic_cast<wxListBox*>(w);
		w->SetBackgroundColour(isInput ? ctrlBg : winBg);
		w->SetForegroundColour(fg);
		for (wxWindow* child : w->GetChildren()) self(self, child);
		w->Refresh(true);
		w->Update();
	};
	paint(paint, this);
#endif

	if (identityErrorLbl_) {
		identityErrorLbl_->SetForegroundColour(dark ? wxColour(248, 113, 113) : wxColour(200, 30, 30));
		identityErrorLbl_->Refresh(true);
	}
	if (depsAdminWarn_) {
		depsAdminWarn_->SetForegroundColour(dark ? wxColour(248, 113, 113) : wxColour(180, 40, 20));
		depsAdminWarn_->Refresh(true);
	}
	if (doctorPanel_) {
		const wxColour wBg = dark ? wxColour(22, 26, 34) : wxColour(241, 244, 249);
		const wxColour cBg = dark ? wxColour(32, 38, 50) : wxColour(255, 255, 255);
		const wxColour fg = dark ? wxColour(232, 236, 242) : wxColour(18, 22, 29);
		doctorPanel_->applyTheme(dark, wBg, cBg, fg, accent);
	}
	Layout();
	Refresh(true);
	Update();
}

void WizardFrame::refreshThemePreview() {
	const std::string t = themeChoice_->GetStringSelection().ToStdString();
	const bool dark = (t == "dark");
	const wxColour bg = dark ? wxColour(28, 30, 36) : wxColour(245, 247, 250);
	wxColour accent(37, 99, 235);
	accent.Set(accentCtrl_->GetValue());
	themePreviewPanel_->SetBackgroundColour(bg);
	themePreviewLabel_->SetForegroundColour(accent);
	themePreviewPanel_->Refresh();
}

void WizardFrame::refreshLicenseSummary() {
	readUiToConfig();
	Engine::ResolveRequest req;
	req.modules = cfg_.modules;
	req.appLicense = cfg_.licenseSpdx;
	const Engine::Resolution res = Engine::Resolve(catalog_, req);
	std::ostringstream ss;
	ss << "Selected: " << cfg_.licenseSpdx << "\n";
	if (res.licenses.empty()) {
		ss << "No licence conflicts with current libraries.\n";
	}
	else {
		for (const auto& li : res.licenses) {
			const char* lvl = li.level == Engine::LicenseIssue::Level::Error ? "ERROR"
				: li.level == Engine::LicenseIssue::Level::Warning ? "WARNING" : "NOTE";
			ss << "[" << lvl << "] " << li.library << ": " << li.message << "\n";
		}
	}
	licenseStatusCtrl_->SetValue(wxString::FromUTF8(ss.str()));
}

void WizardFrame::selectLibraryNode(const std::string& libKey) {
	selectedLibKey_ = libKey.empty() ? "__core__" : libKey;

	const bool dark = (uiTheme_ == "dark") ||
		(uiTheme_ == "system" && wxSystemSettings::GetAppearance().IsDark());
	const wxColour selBg = dark ? wxColour(42, 58, 82) : wxColour(219, 234, 254);

	for (auto& [k, panel] : libRowPanels_) {
		if (!panel) continue;
		if (k == selectedLibKey_) {
			panel->SetBackgroundColour(selBg);
		}
		else {
			panel->SetBackgroundColour(wxNullColour);
		}
		panel->Refresh();
	}

	const bool showAll = showAllModulesCheck_ && showAllModulesCheck_->GetValue();
	if (libDetailHeader_) {
		if (showAll) {
			libDetailHeader_->SetLabelText(wxString::FromUTF8(
				"Showing ALL modules (" + std::to_string(catalog_.modules.size()) +
				") | Active selection: " + selectedLibKey_));
		}
		else if (selectedLibKey_ == "__core__") {
			libDetailHeader_->SetLabelText("Core Built-in Modules (no 3rd-party dependencies required)");
		}
		else if (const Engine::Library* lib = catalog_.library(selectedLibKey_)) {
			std::string bundleRoot = libsRootPref_;
			if (useSharedRootCheck_ && useSharedRootCheck_->GetValue() && sharedRootCtrl_) {
				const std::string sr = trim(sharedRootCtrl_->GetValue().ToStdString());
				if (!sr.empty()) bundleRoot = sr;
			}
			Engine::DepSetting ds;
			ds.sharedRoot = bundleRoot;
			if (auto it = cfg_.deps.find(selectedLibKey_); it != cfg_.deps.end()) {
				ds.sourcePath = it->second.sourcePath;
				ds.envVar = it->second.envVar;
			}
			const Engine::DoctorEntry rep = Engine::VerifyLibrary(catalog_, selectedLibKey_, ds);
			const bool ok = rep.found && rep.hasInclude &&
				(lib->buildType == "header-only" || (lib->libs.empty() && lib->dlls.empty()) || rep.hasLib);
			std::string hdr = lib->name + " (" + selectedLibKey_ + ")  [" + (ok ? "Installed" : "Missing") + "]";
			if (lib->x64Only) hdr += "  [x64 only]";
			if (!lib->envVar.empty()) hdr += "  Env: " + lib->envVar;
			if (!lib->license.empty()) hdr += "  License: " + lib->license;
			if (!rep.value.empty()) hdr += "\nPath: " + rep.value;
			else if (!rep.detail.empty()) hdr += "\nStatus: " + rep.detail;
			if (lib->x64Only) {
				hdr += "\nNote: 64-bit (x64) only — 32-bit (Win32) builds compile without this library.";
			}
			if (selectedLibKey_ == "wxwidgets") {
				hdr += "\nBase GUI framework (always enabled; see 'Core Built-in Modules' for built-in wxWidgets features).";
			}
			libDetailHeader_->SetLabelText(wxString::FromUTF8(hdr));
		}
		else {
			libDetailHeader_->SetLabelText(wxString::FromUTF8(selectedLibKey_));
		}
	}

	if (!modulesRightScroll_) return;
	for (auto& [mid, cb] : moduleChecks_) {
		if (!cb) continue;
		if (showAll) {
			cb->Show(true);
			continue;
		}
		const Engine::Module* mod = catalog_.module(mid);
		if (!mod) {
			cb->Show(false);
			continue;
		}
		bool match = false;
		if (selectedLibKey_ == "__core__") {
			match = mod->libraries.empty();
		}
		else {
			for (const auto& lid : mod->libraries) {
				if (lid == selectedLibKey_) {
					match = true;
					break;
				}
				if (const Engine::Library* depLib = catalog_.library(lid)) {
					if (std::find(depLib->deps.begin(), depLib->deps.end(), selectedLibKey_) != depLib->deps.end()) {
						match = true;
						break;
					}
				}
			}
		}
		cb->Show(match);
	}
	modulesRightScroll_->Layout();
	modulesRightScroll_->FitInside();
	modulesRightScroll_->Scroll(0, 0);
	if (libDetailHeader_ && libDetailHeader_->GetParent()) {
		libDetailHeader_->GetParent()->Layout();
	}
}

void WizardFrame::syncLibraryChecksFromModules() {
	for (auto& [key, lcb] : libChecks_) {
		if (!lcb) continue;
		if (key == "wxwidgets") {
			lcb->SetValue(true);
			continue;
		}
		bool anyActive = false;
		for (const auto& [mid, mcb] : moduleChecks_) {
			if (!mcb || !mcb->GetValue()) continue;
			const Engine::Module* mod = catalog_.module(mid);
			if (!mod) continue;
			if (key == "__core__") {
				if (mod->libraries.empty()) {
					anyActive = true;
					break;
				}
			}
			else if (std::find(mod->libraries.begin(), mod->libraries.end(), key) != mod->libraries.end()) {
				anyActive = true;
				break;
			}
		}
		lcb->SetValue(anyActive);
	}
}

void WizardFrame::refreshLibraryInstallBadges() {
	std::string bundleRoot = libsRootPref_;
	if (useSharedRootCheck_ && useSharedRootCheck_->GetValue() && sharedRootCtrl_) {
		const std::string sr = trim(sharedRootCtrl_->GetValue().ToStdString());
		if (!sr.empty()) bundleRoot = sr;
	}
	const bool dark = (uiTheme_ == "dark") ||
		(uiTheme_ == "system" && wxSystemSettings::GetAppearance().IsDark());
	const wxColour coreCol = dark ? wxColour(96, 165, 250) : wxColour(37, 99, 235);
	const wxColour okCol = dark ? wxColour(74, 222, 128) : wxColour(22, 163, 74);
	const wxColour missCol = dark ? wxColour(251, 191, 36) : wxColour(180, 83, 9);

	for (auto& [key, lbl] : libStatusLabels_) {
		if (!lbl) continue;
		if (key == "__core__") {
			lbl->SetLabel("[Built-in]");
			lbl->SetForegroundColour(coreCol);
			continue;
		}
		const Engine::Library* lib = catalog_.library(key);
		if (!lib) continue;
		Engine::DepSetting ds;
		ds.sharedRoot = bundleRoot;
		if (auto it = cfg_.deps.find(key); it != cfg_.deps.end()) {
			ds.sourcePath = it->second.sourcePath;
			ds.envVar = it->second.envVar;
		}
		const Engine::DoctorEntry rep = Engine::VerifyLibrary(catalog_, key, ds);
		const bool ok = rep.found && rep.hasInclude &&
			(lib->buildType == "header-only" || (lib->libs.empty() && lib->dlls.empty()) || rep.hasLib);
		lbl->SetLabel(ok ? "[OK]" : "[Missing]");
		lbl->SetForegroundColour(ok ? okCol : missCol);
		lbl->SetToolTip(wxString::FromUTF8(rep.detail));
	}
	if (libsScroll_) {
		libsScroll_->Layout();
		libsScroll_->FitInside();
	}
	selectLibraryNode(selectedLibKey_);
}

void WizardFrame::applyModulesFilter() {
	const std::string qRaw = modulesFilterCtrl_ ? trim(modulesFilterCtrl_->GetValue().ToStdString()) : "";
	auto toLower = [](std::string s) {
		for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
		return s;
	};
	const std::string q = toLower(qRaw);

	for (auto& [key, panel] : libRowPanels_) {
		if (!panel) continue;
		if (q.empty()) {
			panel->Show(true);
			continue;
		}
		bool hit = (toLower(key).find(q) != std::string::npos);
		if (!hit && key == "__core__") {
			hit = (std::string("core built-in modules").find(q) != std::string::npos);
		}
		if (!hit) {
			if (const Engine::Library* lib = catalog_.library(key)) {
				hit = (toLower(lib->name).find(q) != std::string::npos) ||
					(toLower(lib->envVar).find(q) != std::string::npos);
			}
		}
		if (!hit) {
			for (const auto& [mid, mod] : catalog_.modules) {
				const bool belongs = (key == "__core__")
					? mod.libraries.empty()
					: (std::find(mod.libraries.begin(), mod.libraries.end(), key) != mod.libraries.end());
				if (!belongs) continue;
				if (toLower(mid).find(q) != std::string::npos ||
					toLower(mod.name).find(q) != std::string::npos ||
					toLower(mod.category).find(q) != std::string::npos) {
					hit = true;
					break;
				}
			}
		}
		panel->Show(hit);
	}
	if (libsScroll_) {
		libsScroll_->Layout();
		libsScroll_->FitInside();
	}
}

void WizardFrame::refreshModulesSummary() {
	readUiToConfig();
	Engine::ResolveRequest req;
	req.modules = cfg_.modules;
	req.appLicense = cfg_.licenseSpdx;
	const Engine::Resolution res = Engine::Resolve(catalog_, req);
	std::ostringstream ss;
	ss << "MODULES (" << res.modules.size() << "):\n  ";
	for (size_t i = 0; i < res.modules.size(); ++i) {
		if (i > 0) ss << (i % 6 == 0 ? ",\n  " : ", ");
		ss << res.modules[i];
	}
	ss << "\n\nLIBRARIES (" << res.libraries.size() << "):\n  ";
	std::vector<std::string> x64OnlyNames;
	for (size_t i = 0; i < res.libraries.size(); ++i) {
		if (i > 0) ss << ", ";
		ss << res.libraries[i];
		if (const Engine::Library* lib = catalog_.library(res.libraries[i]); lib && lib->x64Only) {
			x64OnlyNames.push_back(res.libraries[i]);
		}
	}
	if (!x64OnlyNames.empty()) {
		ss << "\n\n32-BIT (Win32) NOTE:\n  [i] x64-only (32-bit Win32 builds compile without these): ";
		for (size_t i = 0; i < x64OnlyNames.size(); ++i) {
			if (i > 0) ss << ", ";
			ss << x64OnlyNames[i];
		}
	}
	if (!res.errors.empty()) {
		ss << "\n\nERRORS:";
		for (const auto& e : res.errors) ss << "\n  [!] " << e;
	}
	if (!res.licenses.empty()) {
		ss << "\n\nLICENSE NOTES:";
		for (const auto& li : res.licenses) {
			const char* tag = li.level == Engine::LicenseIssue::Level::Error ? "ERROR"
				: (li.level == Engine::LicenseIssue::Level::Warning ? "WARN" : "NOTE");
			ss << "\n  [" << tag << "] " << li.library << ": " << li.message;
		}
	}
	moduleStatusCtrl_->SetValue(wxString::FromUTF8(ss.str()));
}

void WizardFrame::runGenerate(bool dryRun) {
	readUiToConfig();
	if (!validateRequiredFields(true)) return;
	cfg_.dryRun = dryRun;

	const Engine::BinaryCopyEstimate est = Engine::EstimateBinaryCopy(catalog_, cfg_);
	if (!dryRun && !est.libraries.empty()) {
		std::ostringstream ask;
		ask << "Libraries selected for copying (binaries / sources): " << est.libraries.size() << "\n\n";
		bool anyMissing = false;
		for (const auto& d : est.libraries) {
			ask << "  - " << d.libraryId << ": " << d.detail << "\n";
			if (!d.found) anyMissing = true;
		}
		const double mb = static_cast<double>(est.totalBytes) / (1024.0 * 1024.0);
		ask << "\nTotal files : " << est.totalFiles
		    << wxString::Format("\nTotal size  : %.1f MB (%.2f GB)", mb, mb / 1024.0).ToStdString()
		    << wxString::Format("\nApprox. time: %.1f seconds", est.estimatedSeconds).ToStdString();
		if (anyMissing) {
			ask << "\n\n[!] One or more libraries are missing; run Dependency Doctor or set Source Path first.";
		}
		ask << "\n\nProceed with copying and project generation?";
		if (wxMessageBox(wxString::FromUTF8(ask.str()), "Confirm Library Copy",
				wxYES_NO | wxICON_QUESTION, this) != wxYES) {
			return;
		}
	}

	const Engine::GenerateReport rep = Engine::Generate(catalog_, root_, cfg_);
	std::ostringstream ss;
	ss << "============================================================\n";
	ss << (dryRun ? "  DRY RUN PREVIEW" : "  PROJECT GENERATION RESULT") << "\n";
	ss << "============================================================\n";
	ss << "  Status      : " << (rep.ok ? "OK" : "FAILED") << "\n";
	ss << "  Project     : " << cfg_.appName << " (" << cfg_.identifier << ")\n";
	ss << "  Destination : " << cfg_.destination << "\n";
	ss << "  Modules     : " << rep.resolution.modules.size() << "\n";
	ss << "  Libraries   : " << rep.resolution.libraries.size() << "\n";
	ss << "  Total files : " << rep.files.size() << "\n";

	if (!rep.errors.empty()) {
		ss << "\n--- ERRORS (" << rep.errors.size() << ") ----------------------------------------\n";
		for (const auto& e : rep.errors) ss << "  [X] " << e << "\n";
	}
	if (!rep.warnings.empty()) {
		ss << "\n--- WARNINGS (" << rep.warnings.size() << ") --------------------------------------\n";
		for (const auto& w : rep.warnings) ss << "  [!] " << w << "\n";
	}
	if (!rep.envCommands.empty()) {
		ss << "\n--- ENVIRONMENT SETUP COMMANDS -----------------------------\n";
		for (const auto& c : rep.envCommands) ss << "  " << c << "\n";
	}

	// Group files by top-level folder for readability.
	std::map<std::string, std::vector<std::string>> byFolder;
	for (const auto& f : rep.files) {
		const size_t slash = f.find('/');
		const std::string grp = (slash == std::string::npos) ? "(root)" : f.substr(0, slash + 1);
		byFolder[grp].push_back(f);
	}
	ss << "\n--- FILES BY FOLDER ----------------------------------------\n";
	for (const auto& [grp, list] : byFolder) {
		ss << "\n  " << grp << " (" << list.size() << ")\n";
		for (const auto& f : list) ss << "    " << f << "\n";
	}
	previewCtrl_->SetValue(wxString::FromUTF8(ss.str()));

	if (!dryRun) {
		if (rep.ok) {
			wxMessageBox("Project generated in:\n" + wxString::FromUTF8(cfg_.destination),
				"wxAppCreator", wxOK | wxICON_INFORMATION, this);
		}
		else {
			wxMessageBox("Generation failed. See Preview log for details.",
				"wxAppCreator", wxOK | wxICON_ERROR, this);
		}
	}
}

void WizardFrame::onStepChanged(wxCommandEvent&) {
	const int sel = stepList_->GetSelection();
	if (sel >= 0 && sel < static_cast<int>(book_->GetPageCount())) {
		book_->SetSelection(static_cast<size_t>(sel));
		backBtn_->Enable(sel > 0);
		nextBtn_->Enable(sel + 1 < static_cast<int>(book_->GetPageCount()));
	}
}

void WizardFrame::onBack(wxCommandEvent&) {
	const int sel = stepList_->GetSelection();
	if (sel > 0) {
		stepList_->SetSelection(sel - 1);
		wxCommandEvent dummy;
		onStepChanged(dummy);
	}
}

void WizardFrame::onNext(wxCommandEvent&) {
	const int sel = stepList_->GetSelection();
	if (sel + 1 < static_cast<int>(book_->GetPageCount())) {
		stepList_->SetSelection(sel + 1);
		wxCommandEvent dummy;
		onStepChanged(dummy);
	}
}

void WizardFrame::onPresetSelected(wxCommandEvent&) {
	const int sel = presetChoice_->GetSelection();
	if (sel <= 0) return;
	const std::string name = presetChoice_->GetString(static_cast<unsigned int>(sel)).ToStdString();
	const fs::path p = fs::path(root_) / "presets" / (name + ".json");
	std::string reason;
	Engine::ProjectConfig loaded;
	if (!Engine::LoadProjectConfigFile(p.string(), loaded, reason)) {
		wxMessageBox(wxString::FromUTF8(reason), "Preset", wxOK | wxICON_ERROR, this);
		return;
	}
	cfg_ = std::move(loaded);
	idManuallyEdited_ = false;
	loadConfigToUi();
}

void WizardFrame::onLoadJson(wxCommandEvent&) {
	wxFileDialog dlg(this, "Load project config", "", "", "JSON files (*.json)|*.json", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
	if (dlg.ShowModal() != wxID_OK) return;
	std::string reason;
	Engine::ProjectConfig loaded;
	if (!Engine::LoadProjectConfigFile(dlg.GetPath().ToStdString(), loaded, reason)) {
		wxMessageBox(wxString::FromUTF8(reason), "Load JSON", wxOK | wxICON_ERROR, this);
		return;
	}
	cfg_ = std::move(loaded);
	idManuallyEdited_ = (!cfg_.identifier.empty() && cfg_.identifier != makeIdentifier(cfg_.appName));
	loadConfigToUi();
}

void WizardFrame::onSaveJson(wxCommandEvent&) {
	readUiToConfig();
	if (!validateRequiredFields(false)) return;
	wxFileDialog dlg(this, "Save project config", "", "project.json", "JSON files (*.json)|*.json", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
	if (dlg.ShowModal() != wxID_OK) return;
	std::string reason;
	if (!Engine::SaveProjectConfigFile(dlg.GetPath().ToStdString(), cfg_, reason)) {
		wxMessageBox(wxString::FromUTF8(reason), "Save JSON", wxOK | wxICON_ERROR, this);
	}
}

void WizardFrame::onBrowseDest(wxCommandEvent&) {
	wxDirDialog dlg(this, "Select destination folder", destCtrl_->GetValue());
	if (dlg.ShowModal() == wxID_OK) destCtrl_->SetValue(dlg.GetPath());
}

void WizardFrame::onAppNameChanged(wxCommandEvent&) {
	clearFieldError(appNameCtrl_, "e.g. Reactor Control");
	if (!idManuallyEdited_) {
		idCtrl_->ChangeValue(wxString::FromUTF8(makeIdentifier(appNameCtrl_->GetValue().ToStdString())));
		clearFieldError(idCtrl_, "e.g. ReactorControl");
	}
}

void WizardFrame::setFieldError(wxTextCtrl* ctrl, const wxString& hint) {
	if (!ctrl) return;
	bool dark = false;
	if (uiTheme_ == "dark") dark = true;
	else if (uiTheme_ == "system") dark = wxSystemSettings::GetAppearance().IsDark();

	ctrl->SetBackgroundColour(dark ? wxColour(90, 30, 34) : wxColour(254, 226, 226));
	ctrl->SetForegroundColour(dark ? wxColour(254, 202, 202) : wxColour(153, 27, 27));
	ctrl->SetHint(hint);
	ctrl->Refresh(true);
}

void WizardFrame::clearFieldError(wxTextCtrl* ctrl, const wxString& defaultHint) {
	if (!ctrl) return;
#if wxCHECK_VERSION(3, 3, 0)
	ctrl->SetBackgroundColour(wxNullColour);
	ctrl->SetForegroundColour(wxNullColour);
#else
	bool dark = false;
	if (uiTheme_ == "dark") dark = true;
	else if (uiTheme_ == "system") dark = wxSystemSettings::GetAppearance().IsDark();

	wxColour accent(56, 189, 248);
	accent.Set(wxString::FromUTF8(uiAccentHex_));
	const auto mix = [](unsigned char a, unsigned char b, int pct) {
		return static_cast<unsigned char>((a * (100 - pct) + b * pct) / 100);
	};
	const wxColour baseCtrl = dark ? wxColour(32, 38, 50) : wxColour(255, 255, 255);
	const wxColour ctrlBg(mix(baseCtrl.Red(), accent.Red(), 4), mix(baseCtrl.Green(), accent.Green(), 4), mix(baseCtrl.Blue(), accent.Blue(), 4));
	const wxColour fg = dark ? wxColour(232, 236, 242) : wxColour(18, 22, 29);
	ctrl->SetBackgroundColour(ctrlBg);
	ctrl->SetForegroundColour(fg);
#endif
	ctrl->SetHint(defaultHint);
	ctrl->Refresh(true);

	if (identityErrorLbl_ && identityErrorLbl_->IsShown()) {
		const bool appOk = appNameCtrl_ && !trim(appNameCtrl_->GetValue().ToStdString()).empty();
		const bool idOk = idCtrl_ && isValidProjectIdentifier(trim(idCtrl_->GetValue().ToStdString()));
		const bool destOk = destCtrl_ && !trim(destCtrl_->GetValue().ToStdString()).empty();
		if (appOk && idOk && destOk) {
			identityErrorLbl_->Hide();
			if (identityPage_) identityPage_->Layout();
		}
	}
}

void WizardFrame::clearAllFieldErrors() {
	clearFieldError(appNameCtrl_, "e.g. Reactor Control");
	clearFieldError(idCtrl_, "e.g. ReactorControl");
	clearFieldError(destCtrl_, "Select output folder...");
	if (identityErrorLbl_) {
		identityErrorLbl_->SetLabel("");
		identityErrorLbl_->Hide();
		if (identityPage_) identityPage_->Layout();
	}
}

bool WizardFrame::validateRequiredFields(bool requireDestination) {
	clearAllFieldErrors();

	const std::string appName = appNameCtrl_ ? trim(appNameCtrl_->GetValue().ToStdString()) : std::string();
	const std::string identifier = idCtrl_ ? trim(idCtrl_->GetValue().ToStdString()) : std::string();
	const std::string destination = destCtrl_ ? trim(destCtrl_->GetValue().ToStdString()) : std::string();

	wxTextCtrl* firstBad = nullptr;
	std::vector<std::string> problems;

	if (appName.empty()) {
		setFieldError(appNameCtrl_, "Cannot be empty");
		if (!firstBad) firstBad = appNameCtrl_;
		problems.push_back("Application name cannot be empty");
	}
	if (identifier.empty()) {
		setFieldError(idCtrl_, "Cannot be empty");
		if (!firstBad) firstBad = idCtrl_;
		problems.push_back("Project identifier cannot be empty");
	}
	else if (!isValidProjectIdentifier(identifier)) {
		setFieldError(idCtrl_, "Letters, digits, or '_' only");
		if (!firstBad) firstBad = idCtrl_;
		problems.push_back("Project identifier must start with a letter/_ and contain only letters, digits, or '_'");
	}
	if (requireDestination && destination.empty()) {
		setFieldError(destCtrl_, "Cannot be empty");
		if (!firstBad) firstBad = destCtrl_;
		problems.push_back("Destination folder cannot be empty");
	}

	if (!firstBad) return true;

	if (identityErrorLbl_) {
		bool dark = false;
		if (uiTheme_ == "dark") dark = true;
		else if (uiTheme_ == "system") dark = wxSystemSettings::GetAppearance().IsDark();

		std::string msg;
		for (size_t i = 0; i < problems.size(); ++i) {
			if (i > 0) msg += " | ";
			msg += problems[i];
		}
		identityErrorLbl_->SetForegroundColour(dark ? wxColour(248, 113, 113) : wxColour(200, 30, 30));
		identityErrorLbl_->SetLabel(wxString::FromUTF8(msg));
		identityErrorLbl_->Show();
		if (identityPage_) identityPage_->Layout();
	}

	if (mainNotebook_ && creatorPage_) {
		const int creatorIdx = mainNotebook_->GetPageIndex(creatorPage_);
		if (creatorIdx != wxNOT_FOUND && mainNotebook_->GetSelection() != creatorIdx) {
			mainNotebook_->SetSelection(static_cast<size_t>(creatorIdx));
		}
	}
	if (stepList_ && book_) {
		stepList_->SetSelection(0);
		wxCommandEvent dummy;
		onStepChanged(dummy);
	}
	if (firstBad) firstBad->SetFocus();
	return false;
}

void WizardFrame::onBuildsQuick(wxCommandEvent& evt) {
	const auto& allBuilds = Engine::AllBuildTargets();
	for (size_t i = 0; i < allBuilds.size() && i < buildChecks_.size(); ++i) {
		bool check = false;
		if (evt.GetId() == ID_QUICK_ALL) check = true;
		else if (evt.GetId() == ID_QUICK_X64) check = (allBuilds[i].platform == "x64");
		else if (evt.GetId() == ID_QUICK_REL_DBG)
			check = (allBuilds[i].platform == "x64" && (allBuilds[i].config == "Debug" || allBuilds[i].config == "Release"));
		buildChecks_[i]->SetValue(check);
	}
}

void WizardFrame::onModuleToggled(wxCommandEvent&) {
	refreshModulesSummary();
}

void WizardFrame::onDryRun(wxCommandEvent&) {
	runGenerate(true);
}

void WizardFrame::onGenerate(wxCommandEvent&) {
	runGenerate(false);
}

void WizardFrame::onDoctor() {
	if (!mainNotebook_) return;
	if (doctorPanel_) {
		const int idx = mainNotebook_->GetPageIndex(doctorPanel_);
		if (idx != wxNOT_FOUND) {
			mainNotebook_->SetSelection(static_cast<size_t>(idx));
			return;
		}
	}

	DependencyDoctorPanel::Callbacks cbs;
	cbs.onLibsRootChanged = [this](const std::string& p) {
		libsRootPref_ = p;
		saveUiPrefs();
	};
	cbs.onPrebuildsRootChanged = [this](const std::string& p) {
		prebuildsRootPref_ = p;
		saveUiPrefs();
	};
	cbs.onToolchainChanged = [this](const std::string& tc) {
		depsToolchainPref_ = tc;
		saveUiPrefs();
	};
	cbs.onCatalogReloadRequested = [this]() {
		reloadCatalogFromDisk();
	};
	cbs.onRestartAsAdminRequested = [this]() {
		restartAsAdmin();
	};
	cbs.onDetachLogRequested = [this](wxPanel* logPane) {
		if (!mainNotebook_ || !logPane) return;
		detachedLogPane_ = logPane;
		logPane->Reparent(mainNotebook_);
		logPane->Show();
		mainNotebook_->AddPage(logPane, "Doctor Log", true);
	};

	doctorPanel_ = new DependencyDoctorPanel(mainNotebook_, root_, catalog_, libsRootPref_, std::move(cbs), prebuildsRootPref_);
	if (!depsToolchainPref_.empty() && depsToolchainPref_ != "msvc") doctorPanel_->setToolchain(depsToolchainPref_);
	bool dark = false;
	if (uiTheme_ == "dark") dark = true;
	else if (uiTheme_ == "system") dark = wxSystemSettings::GetAppearance().IsDark();
	wxColour accent(56, 189, 248);
	accent.Set(wxString::FromUTF8(uiAccentHex_));
	const wxColour wBg = dark ? wxColour(22, 26, 34) : wxColour(241, 244, 249);
	const wxColour cBg = dark ? wxColour(32, 38, 50) : wxColour(255, 255, 255);
	const wxColour fg = dark ? wxColour(232, 236, 242) : wxColour(18, 22, 29);
	doctorPanel_->applyTheme(dark, wBg, cBg, fg, accent);

	mainNotebook_->AddPage(doctorPanel_, "Dependency Doctor", true);
}

void WizardFrame::openDependencyDoctor(const std::string& initialLibsRoot) {
	if (!initialLibsRoot.empty()) {
		libsRootPref_ = initialLibsRoot;
		saveUiPrefs();
	}
	onDoctor();
}

void WizardFrame::onAbout() {
	CreatorAboutDialog dlg(this, root_, catalog_);
	dlg.ShowModal();
}
