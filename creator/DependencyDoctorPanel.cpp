/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#include "DependencyDoctorPanel.h"

#include <wx/clipbrd.h>
#include <wx/dcbuffer.h>
#include <wx/dialog.h>
#include <wx/dirdlg.h>
#include <wx/frame.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/utils.h>
#include <wx/wrapsizer.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <wbemidl.h>
#include <comdef.h>
#ifdef _MSC_VER
#pragma comment(lib, "wbemuuid.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "pdh.lib")
#endif
#else
#include <cstdio>
#include <cstring>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace {

	bool hasMixedCeresAbseil(const fs::path& outRoot) {
		std::error_code ec;
		const fs::path ceresRoot = outRoot / "ceres";
		for (const char* arch : { "x64", "x86" }) {
			if (fs::exists(ceresRoot / arch / "Release" / "lib" / "absl_based.lib", ec)) return true;
			if (fs::exists(ceresRoot / arch / "Debug" / "lib" / "absl_base.lib", ec)) return true;
			if (fs::exists(ceresRoot / arch / "Release" / "dll" / "abseil_dlld.dll", ec)) return true;
			if (fs::exists(ceresRoot / arch / "Debug" / "dll" / "abseil_dll.dll", ec)) return true;
		}
		return false;
	}

	std::string toUpperAscii(std::string s) {
		for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
		return s;
	}

	std::string toLowerAscii(std::string s) {
		for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		return s;
	}

	std::string trimAscii(const std::string& s) {
		size_t a = 0;
		while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
		size_t b = s.size();
		while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
		return s.substr(a, b - a);
	}

	std::vector<std::string> splitCommaList(const std::string& s) {
		std::vector<std::string> out;
		std::stringstream ss(s);
		std::string item;
		while (std::getline(ss, item, ',')) {
			const std::string t = trimAscii(item);
			if (!t.empty()) out.push_back(t);
		}
		return out;
	}

	int classifyLogLine(const std::string& line) {
		const std::string low = toLowerAscii(line);
		if (low.find("[error]") != std::string::npos || low.find("error c") != std::string::npos
			|| low.find("fatal error") != std::string::npos || low.find("lnk20") != std::string::npos
			|| low.find("lnk11") != std::string::npos || low.find("failed") != std::string::npos
			|| low.find("fatal:") != std::string::npos) {
			return 4;
		}
		if (low.find("[warn]") != std::string::npos || low.find("warning ") != std::string::npos
			|| low.find("warning:") != std::string::npos || low.find("[note]") != std::string::npos) {
			return 3;
		}
		if (low.find("[ok]") != std::string::npos || low.find("[set]") != std::string::npos
			|| low.find("up to date") != std::string::npos || low.find("finished") != std::string::npos) {
			return 2;
		}
		if (!line.empty() && line[0] == '>') return 1;
		return 0;
	}

	bool hasAnyFileWithExt(const fs::path& dir, const std::string& ext) {
		std::error_code ec;
		if (!fs::is_directory(dir, ec)) return false;
		for (const auto& entry : fs::recursive_directory_iterator(dir, fs::directory_options::skip_permission_denied, ec)) {
			if (ec) break;
			if (entry.is_regular_file(ec) && toLowerAscii(entry.path().extension().string()) == ext) {
				return true;
			}
		}
		return false;
	}

	bool hasFileWithExtDirect(const fs::path& dir, const std::string& ext) {
		std::error_code ec;
		if (!fs::is_directory(dir, ec)) return false;
		for (const auto& entry : fs::directory_iterator(dir, fs::directory_options::skip_permission_denied, ec)) {
			if (ec) break;
			if (entry.is_regular_file(ec) && toLowerAscii(entry.path().extension().string()) == ext) {
				return true;
			}
		}
		return false;
	}

	std::string probeMsvcArchSummary(const fs::path& baseDir, bool x64Only) {
		auto hasAny = [&](std::initializer_list<fs::path> dirs, const char* ext1, const char* ext2 = nullptr) -> bool {
			for (const auto& d : dirs) {
				if (hasFileWithExtDirect(d, ext1)) return true;
				if (ext2 && hasFileWithExtDirect(d, ext2)) return true;
			}
			return false;
		};
		int x64Hits = 0;
		if (hasAny({ baseDir / "x64/Release/lib", baseDir / "x64/Release", baseDir / "lib/x64/Release", baseDir / "lib/x64" }, ".lib")) ++x64Hits;
		if (hasAny({ baseDir / "x64/Debug/lib", baseDir / "x64/Debug", baseDir / "lib/x64/Debug" }, ".lib")) ++x64Hits;
		if (hasAny({ baseDir / "x64/Release/dll", baseDir / "bin/x64/Release", baseDir / "bin/x64" }, ".dll", ".lib")) ++x64Hits;
		if (hasAny({ baseDir / "x64/Debug/dll", baseDir / "bin/x64/Debug" }, ".dll", ".lib")) ++x64Hits;

		if (x64Only) {
			if (x64Hits >= 4) return "x64:4/4 (x64-only, prob OK)";
			if (x64Hits > 0) return "x64:" + std::to_string(x64Hits) + "/4 (x64-only, partial)";
			return "x64:0/4";
		}

		int x86Hits = 0;
		if (hasAny({ baseDir / "x86/Release/lib", baseDir / "x86/Release", baseDir / "Win32/Release", baseDir / "lib/Win32/Release", baseDir / "lib/Win32" }, ".lib")) ++x86Hits;
		if (hasAny({ baseDir / "x86/Debug/lib", baseDir / "x86/Debug", baseDir / "Win32/Debug", baseDir / "lib/Win32/Debug" }, ".lib")) ++x86Hits;
		if (hasAny({ baseDir / "x86/Release/dll", baseDir / "bin/Win32/Release", baseDir / "bin/x86" }, ".dll", ".lib")) ++x86Hits;
		if (hasAny({ baseDir / "x86/Debug/dll", baseDir / "bin/Win32/Debug" }, ".dll", ".lib")) ++x86Hits;

		if (x64Hits == 4 && x86Hits == 4) return "x64:4/4 x86:4/4 prob OK";
		if (x64Hits > 0 && x86Hits == 0) return "x64:" + std::to_string(x64Hits) + "/4 x86:0/4 no x86";
		if (x64Hits == 0 && x86Hits > 0) return "x64:0/4 x86:" + std::to_string(x86Hits) + "/4 no x64";
		return "x64:" + std::to_string(x64Hits) + "/4 x86:" + std::to_string(x86Hits) + "/4 partial";
	}

	std::string defaultLibsRootForStartup(const std::string& initialLibsRoot) {
		if (!initialLibsRoot.empty()) return initialLibsRoot;
		std::error_code ec;
		const fs::path bundled = fs::current_path(ec) / "lib_dependencies";
		return bundled.string();
	}

	struct ToolchainInfo {
		const char* id;
		const char* label;
		const char* tip;
	};

	// Same ids as tools\check_compilers.bat / tools\toolchain.bat (or tools/check_compilers.sh on Linux).
	const ToolchainInfo kToolchains[] = {
#ifdef _WIN32
		{ "msvc", "MSVC", "Visual Studio / Build Tools (default): x64 + x86, *.lib" },
		{ "ucrt64", "UCRT64", "MSYS2 UCRT64: GCC + libstdc++, x64, *.a" },
		{ "mingw32", "MINGW32", "MSYS2 MINGW32: GCC + libstdc++, x86 (legacy msvcrt), *.a" },
		{ "clang64", "CLANG64", "MSYS2 CLANG64: Clang + libc++, x64, *.a" },
		{ "clangarm64", "CLANGARM64", "MSYS2 CLANGARM64: Clang + libc++, ARM64 (Windows on ARM PCs only), *.a" },
		{ "llvm-mingw", "llvm-mingw", "llvm-mingw: Clang + libc++, x64 / x86 / ARM64, *.a" },
#else
		{ "gcc", "GCC", "System GCC (g++ + libstdc++, default): *.a / *.so" },
		{ "clang", "Clang", "LLVM Clang (clang++): *.a / *.so" },
#endif
	};

	const char* const kToolchainMissingTip = "not installed \xE2\x80\x94 see Check compilers";

	bool isKnownToolchain(const std::string& id) {
		for (const auto& t : kToolchains) {
			if (id == t.id) return true;
		}
		return false;
	}

	bool isDefaultToolchain(const std::string& id) {
#ifdef _WIN32
		return id == "msvc";
#else
		return id == "gcc";
#endif
	}

	std::string envValue(const char* name) {
		const char* v = std::getenv(name);
		return v ? std::string(v) : std::string();
	}

#ifndef _WIN32
	fs::path linuxEnvFilePath(bool machineScope) {
		if (machineScope) return "/etc/profile.d/wxappcreator.sh";
		const std::string xdg = envValue("XDG_CONFIG_HOME");
		if (!xdg.empty()) return fs::path(xdg) / "wxAppCreator" / "env.sh";
		const std::string home = envValue("HOME");
		if (!home.empty()) return fs::path(home) / ".config" / "wxAppCreator" / "env.sh";
		return "/tmp/wxAppCreator_env.sh";
	}

	std::string readLinuxEnvVarFromFile(const fs::path& file, const std::string& name) {
		std::ifstream f(file);
		if (!f) return {};
		const std::string prefix = "export " + name + "=";
		std::string line, val;
		while (std::getline(f, line)) {
			const std::string t = trimAscii(line);
			if (t.rfind(prefix, 0) == 0) {
				val = trimAscii(t.substr(prefix.size()));
				if (val.size() >= 2 && ((val.front() == '"' && val.back() == '"') || (val.front() == '\'' && val.back() == '\''))) {
					val = val.substr(1, val.size() - 2);
				}
			}
		}
		return val;
	}

	void ensureShellProfileSourcesEnv(const fs::path& envFile) {
		const std::string home = envValue("HOME");
		if (home.empty()) return;
		const std::string marker = "# wxAppCreator environment";
		const std::string sourceLine = "[ -f \"" + envFile.string() + "\" ] && . \"" + envFile.string() + "\"";
		for (const char* rcName : { ".bashrc", ".profile" }) {
			const fs::path rc = fs::path(home) / rcName;
			std::ifstream in(rc);
			std::string content;
			if (in) {
				std::ostringstream ss;
				ss << in.rdbuf();
				content = ss.str();
			}
			if (content.find(envFile.string()) != std::string::npos) continue;
			std::ofstream out(rc, std::ios::app);
			if (out) {
				if (!content.empty() && content.back() != '\n') out << "\n";
				out << "\n" << marker << "\n" << sourceLine << "\n";
			}
		}
	}
#endif

	// Minimal INI reader: section -> key -> value (keys and sections lower-case).
	std::map<std::string, std::map<std::string, std::string>> readIniFile(const fs::path& file) {
		std::map<std::string, std::map<std::string, std::string>> out;
		std::ifstream f(file);
		if (!f) return out;
		std::string line;
		std::string section;
		while (std::getline(f, line)) {
			const std::string t = trimAscii(line);
			if (t.empty() || t[0] == ';' || t[0] == '#') continue;
			if (t.front() == '[' && t.back() == ']') {
				section = toLowerAscii(trimAscii(t.substr(1, t.size() - 2)));
				continue;
			}
			const size_t eq = t.find('=');
			if (eq == std::string::npos) continue;
			out[section][toLowerAscii(trimAscii(t.substr(0, eq)))] = trimAscii(t.substr(eq + 1));
		}
		return out;
	}

	std::vector<std::string> candidateFoldersForLib(const Engine::Library& lib) {
		std::vector<std::string> out;
		if (!lib.folder.empty()) out.push_back(lib.folder);
		if (!lib.id.empty() && lib.id != lib.folder) out.push_back(lib.id);
		if (lib.id == "lua") {
			out.push_back("libLua\\Lua_builder\\Builds");
			out.push_back("libLua\\Lua_builder");
		}
		else if (lib.id == "serial") {
			out.push_back("wjwwood_serial");
		}
		else if (lib.id == "wxwidgets") {
			out.push_back("wxWidgets");
			out.push_back("wxWidgets-3.3.3");
		}
		return out;
	}

} // namespace

DependencyDoctorPanel::DependencyDoctorPanel(wxWindow* parent,
	const std::string& creatorRoot,
	const Engine::Catalog& catalog,
	const std::string& initialLibsRoot,
	Callbacks callbacks,
	const std::string& initialPrebuildsRoot)
	: wxPanel(parent, wxID_ANY),
	  root_(creatorRoot),
	  catalog_(catalog),
	  cb_(std::move(callbacks)),
	  batchProgressTimer_(this) {
	buildUi();
	setLibsRoot(defaultLibsRootForStartup(initialLibsRoot));
	setPrebuildsRoot(initialPrebuildsRoot);
	refreshAdminStatus();
	scanAll();
}

DependencyDoctorPanel::~DependencyDoctorPanel() {
	batchProgressTimer_.Stop();
	metricsTimer_.Stop();
	if (metricsFloatFrame_) {
		metricsFloatFrame_->Destroy();
		metricsFloatFrame_ = nullptr;
	}
	cancelRequested_ = true;
	killActiveProcess();
	if (worker_.joinable()) worker_.join();
}

void DependencyDoctorPanel::buildUi() {
	auto* rootSizer = new wxBoxSizer(wxVERTICAL);

	splitter_ = new wxSplitterWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
		wxSP_3D | wxSP_LIVE_UPDATE);
	splitter_->SetMinimumPaneSize(140);

	subNotebook_ = new wxNotebook(splitter_, wxID_ANY);
	subNotebook_->AddPage(createLibsTab(subNotebook_), "Libraries && Environment");
	subNotebook_->AddPage(createAddLibTab(subNotebook_), "Add / Register Library");
	subNotebook_->AddPage(createUsageMetricsTab(subNotebook_), "Usage Metrics");

	logPane_ = createLogPane(splitter_);
	splitter_->SplitHorizontally(subNotebook_, logPane_, -210);
	splitter_->SetSashGravity(0.72);

	rootSizer->Add(splitter_, 1, wxEXPAND);
	SetSizer(rootSizer);
}

wxWindow* DependencyDoctorPanel::createLibsTab(wxWindow* parent) {
	auto* page = new wxPanel(parent);
	auto* sizer = new wxBoxSizer(wxVERTICAL);

	// Row 1: Libs Root folder picker
	auto* rootRow = new wxBoxSizer(wxHORIZONTAL);
	rootRow->Add(new wxStaticText(page, wxID_ANY, "Libs Root:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
	libsRootCtrl_ = new wxTextCtrl(page, wxID_ANY);
	rootRow->Add(libsRootCtrl_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
	auto* browseBtn = new wxButton(page, wxID_ANY, "Browse...");
	scanBtn_ = new wxButton(page, wxID_ANY, "Scan / Audit");
	rootRow->Add(browseBtn, 0, wxRIGHT, 6);
	rootRow->Add(scanBtn_, 0);
	sizer->Add(rootRow, 0, wxEXPAND | wxALL, 8);

	// Row 1b: PreBuilds Root folder picker (optional; defaults to <Libs Root>\preBuilds)
	auto* preRow = new wxBoxSizer(wxHORIZONTAL);
	preRow->Add(new wxStaticText(page, wxID_ANY, "PreBuilds Root:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
	prebuildsRootCtrl_ = new wxTextCtrl(page, wxID_ANY);
	prebuildsRootCtrl_->SetHint("Optional (defaults to <Libs Root>\\preBuilds)");
	preRow->Add(prebuildsRootCtrl_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
	auto* browsePreBtn = new wxButton(page, wxID_ANY, "Browse...");
	preRow->Add(browsePreBtn, 0);
	sizer->Add(preRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);

	// Row 2: Admin status & Env Var scope selector
	auto* scopeRow = new wxBoxSizer(wxHORIZONTAL);
	adminStatusLbl_ = new wxStaticText(page, wxID_ANY, "");
	elevateBtn_ = new wxButton(page, wxID_ANY, "Restart as Admin");
	scopeRow->Add(adminStatusLbl_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
	scopeRow->Add(elevateBtn_, 0, wxRIGHT, 14);

	scopeRow->Add(new wxStaticText(page, wxID_ANY, "Env Var Scope:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
	envScopeChoice_ = new wxChoice(page, wxID_ANY);
	envScopeChoice_->Append("User (HKCU)");
	envScopeChoice_->Append("Global / Machine (HKLM)");
	envScopeChoice_->SetSelection(isProcessElevated() ? 1 : 0);
	scopeRow->Add(envScopeChoice_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);

	scopeRow->Add(new wxStaticText(page, wxID_ANY, "CPU Limit:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
	cpuLimitChoice_ = new wxChoice(page, wxID_ANY);
	cpuLimitChoice_->Append("100% (All)");
	cpuLimitChoice_->Append("75%");
	cpuLimitChoice_->Append("50%");
	cpuLimitChoice_->Append("25%");
	cpuLimitChoice_->Append("1 Core");
	cpuLimitChoice_->SetSelection(2);
	cpuLimitChoice_->SetToolTip("Cap parallel compiler jobs (WXAC_BUILD_JOBS) to prevent overheating / 100% CPU lockups.");
	scopeRow->Add(cpuLimitChoice_, 0, wxALIGN_CENTER_VERTICAL);
	sizer->Add(scopeRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);

	// Row 2b: toolchain used by the download/build scripts (docs/COMPILERS.md)
	auto* tcRow = new wxBoxSizer(wxHORIZONTAL);
	tcRow->Add(new wxStaticText(page, wxID_ANY, "Toolchain:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
	bool firstRadio = true;
	for (const auto& t : kToolchains) {
		auto* rb = new wxRadioButton(page, wxID_ANY, wxString::FromUTF8(t.label), wxDefaultPosition, wxDefaultSize,
			firstRadio ? wxRB_GROUP : 0);
		firstRadio = false;
		const std::string id = t.id;
		rb->Bind(wxEVT_RADIOBUTTON, [this, id](wxCommandEvent&) { onToolchainRadio(id); });
		tcRow->Add(rb, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
		toolchainRadios_.emplace_back(id, rb);
	}
	checkCompilersBtn_ = new wxButton(page, wxID_ANY, "Check compilers");
	checkCompilersBtn_->SetToolTip("Run tools\\check_compilers.bat: detect MSVC, MSYS2 and llvm-mingw and show how to install the missing ones.");
	tcRow->AddStretchSpacer(1);
	tcRow->Add(checkCompilersBtn_, 0, wxALIGN_CENTER_VERTICAL);
	sizer->Add(tcRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
	loadToolchainAvailability();
	updateToolchainControls();

	// Row 3: Batch action buttons
	auto* actRow = new wxBoxSizer(wxHORIZONTAL);
	auto* selAllDlBtn = new wxButton(page, wxID_ANY, "All DL");
	auto* selAllBuildBtn = new wxButton(page, wxID_ANY, "All Build");
	checkVerBtn_ = new wxButton(page, wxID_ANY, "Check Versions");
	downloadBtn_ = new wxButton(page, wxID_ANY, "Download Selected");
	buildBtn_ = new wxButton(page, wxID_ANY, "Build Selected");
	applyEnvBtn_ = new wxButton(page, wxID_ANY, "Apply Env Vars");
	abortBtn_ = new wxButton(page, wxID_ANY, "Abort");
	abortBtn_->Enable(false);
	abortBtn_->SetToolTip("Abort the currently running download, build, or version check (terminates active child processes).");
	usageMetricsBtn_ = new wxButton(page, wxID_ANY, "Usage Metrics");
	usageMetricsBtn_->SetToolTip("Open live CPU cores/threads, real-time system usage, and build job headroom metrics.");
	usageMetricsBtn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { openUsageMetricsWindow(); });

	actRow->Add(selAllDlBtn, 0, wxRIGHT, 4);
	actRow->Add(selAllBuildBtn, 0, wxRIGHT, 10);
	actRow->Add(checkVerBtn_, 0, wxRIGHT, 6);
	actRow->Add(downloadBtn_, 0, wxRIGHT, 6);
	actRow->Add(buildBtn_, 0, wxRIGHT, 6);
	actRow->Add(applyEnvBtn_, 0, wxRIGHT, 6);
	actRow->Add(abortBtn_, 0, wxRIGHT, 6);
	actRow->Add(usageMetricsBtn_, 0);
	sizer->Add(actRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

	// Table
	table_ = new wxDataViewListCtrl(page, wxID_ANY, wxDefaultPosition, wxDefaultSize,
		wxDV_ROW_LINES | wxDV_VERT_RULES);
	table_->AppendTextColumn("Library", wxDATAVIEW_CELL_INERT, 130, wxALIGN_LEFT, wxDATAVIEW_COL_RESIZABLE | wxDATAVIEW_COL_SORTABLE);
	table_->AppendToggleColumn("DL", wxDATAVIEW_CELL_ACTIVATABLE, 36, wxALIGN_CENTER);
	table_->AppendToggleColumn("Build", wxDATAVIEW_CELL_ACTIVATABLE, 44, wxALIGN_CENTER);
	table_->AppendTextColumn("Downloaded", wxDATAVIEW_CELL_INERT, 82, wxALIGN_LEFT, wxDATAVIEW_COL_RESIZABLE);
	table_->AppendTextColumn("Built", wxDATAVIEW_CELL_INERT, 72, wxALIGN_LEFT, wxDATAVIEW_COL_RESIZABLE);
	table_->AppendTextColumn("Env Var", wxDATAVIEW_CELL_INERT, 135, wxALIGN_LEFT, wxDATAVIEW_COL_RESIZABLE);
	table_->AppendTextColumn("Scope", wxDATAVIEW_CELL_INERT, 82, wxALIGN_LEFT, wxDATAVIEW_COL_RESIZABLE);
	table_->AppendTextColumn("Local Ver", wxDATAVIEW_CELL_INERT, 85, wxALIGN_LEFT, wxDATAVIEW_COL_RESIZABLE);
	table_->AppendTextColumn("Remote Ver", wxDATAVIEW_CELL_INERT, 85, wxALIGN_LEFT, wxDATAVIEW_COL_RESIZABLE);
	table_->AppendTextColumn("Status", wxDATAVIEW_CELL_INERT, 220, wxALIGN_LEFT, wxDATAVIEW_COL_RESIZABLE);
	sizer->Add(table_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);

	// Bindings
	browseBtn->Bind(wxEVT_BUTTON, &DependencyDoctorPanel::onBrowseLibsRoot, this);
	browsePreBtn->Bind(wxEVT_BUTTON, &DependencyDoctorPanel::onBrowsePrebuildsRoot, this);
	scanBtn_->Bind(wxEVT_BUTTON, &DependencyDoctorPanel::onScanClicked, this);
	elevateBtn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		if (cb_.onRestartAsAdminRequested) cb_.onRestartAsAdminRequested();
	});
	selAllDlBtn->Bind(wxEVT_BUTTON, &DependencyDoctorPanel::onSelectAllDl, this);
	selAllBuildBtn->Bind(wxEVT_BUTTON, &DependencyDoctorPanel::onSelectAllBuild, this);
	checkVerBtn_->Bind(wxEVT_BUTTON, &DependencyDoctorPanel::onCheckVersionsClicked, this);
	downloadBtn_->Bind(wxEVT_BUTTON, &DependencyDoctorPanel::onDownloadSelectedClicked, this);
	buildBtn_->Bind(wxEVT_BUTTON, &DependencyDoctorPanel::onBuildSelectedClicked, this);
	applyEnvBtn_->Bind(wxEVT_BUTTON, &DependencyDoctorPanel::onApplyEnvVarsClicked, this);
	abortBtn_->Bind(wxEVT_BUTTON, &DependencyDoctorPanel::onAbortClicked, this);
	checkCompilersBtn_->Bind(wxEVT_BUTTON, &DependencyDoctorPanel::onCheckCompilersClicked, this);
	table_->Bind(wxEVT_DATAVIEW_ITEM_CONTEXT_MENU, &DependencyDoctorPanel::onContextMenu, this);

	page->SetSizer(sizer);
	return page;
}

wxWindow* DependencyDoctorPanel::createAddLibTab(wxWindow* parent) {
	auto* scroll = new wxScrolledWindow(parent, wxID_ANY);
	scroll->SetScrollRate(10, 10);
	auto* sizer = new wxBoxSizer(wxVERTICAL);

	auto* info = new wxStaticText(scroll, wxID_ANY,
		"Register a new third-party library into libraries/<id>.json (and optionally modules/<id>/module.json).\n"
		"No rebuild of wxAppCreator is required: saving immediately reloads the catalog and enables download/build in Dependency Doctor.");
	sizer->Add(info, 0, wxALL, 10);

	auto* grid = new wxFlexGridSizer(2, 8, 12);
	grid->AddGrowableCol(1, 1);

	auto addRow = [&](const wxString& label, wxWindow* ctrl) {
		grid->Add(new wxStaticText(scroll, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
		grid->Add(ctrl, 1, wxEXPAND);
	};

	addIdCtrl_ = new wxTextCtrl(scroll, wxID_ANY);
	addNameCtrl_ = new wxTextCtrl(scroll, wxID_ANY);
	addVerCtrl_ = new wxTextCtrl(scroll, wxID_ANY, "1.0+");
	addLicenseCtrl_ = new wxTextCtrl(scroll, wxID_ANY, "MIT");
	addUrlCtrl_ = new wxTextCtrl(scroll, wxID_ANY, "https://github.com/");
	addEnvCtrl_ = new wxTextCtrl(scroll, wxID_ANY);
	addFolderCtrl_ = new wxTextCtrl(scroll, wxID_ANY);
	addIncCtrl_ = new wxTextCtrl(scroll, wxID_ANY, "include");
	addLibDirCtrl_ = new wxTextCtrl(scroll, wxID_ANY, "lib/$(Platform)/$(Configuration)");

	addBuildTypeChoice_ = new wxChoice(scroll, wxID_ANY);
	addBuildTypeChoice_->Append("cmake");
	addBuildTypeChoice_->Append("header-only");
	addBuildTypeChoice_->Append("custom");
	addBuildTypeChoice_->SetSelection(0);

	addLinkChoice_ = new wxChoice(scroll, wxID_ANY);
	addLinkChoice_->Append("default");
	addLinkChoice_->Append("static");
	addLinkChoice_->Append("dynamic");
	addLinkChoice_->SetSelection(0);

	addLibsCtrl_ = new wxTextCtrl(scroll, wxID_ANY);
	addSysLibsCtrl_ = new wxTextCtrl(scroll, wxID_ANY);
	addCmakeArgsCtrl_ = new wxTextCtrl(scroll, wxID_ANY);
	addModesCtrl_ = new wxTextCtrl(scroll, wxID_ANY, "envvar,binaries,sources");

	addRow("Library ID (lowercase):", addIdCtrl_);
	addRow("Display Name:", addNameCtrl_);
	addRow("Version:", addVerCtrl_);
	addRow("License (SPDX):", addLicenseCtrl_);
	addRow("GitHub / Repo URL:", addUrlCtrl_);
	addRow("Env Var:", addEnvCtrl_);
	addRow("Folder Name:", addFolderCtrl_);
	addRow("Include Dir:", addIncCtrl_);
	addRow("Lib Dir:", addLibDirCtrl_);
	addRow("Build Type:", addBuildTypeChoice_);
	addRow("Default Link:", addLinkChoice_);
	addRow("Link Libs (comma-sep):", addLibsCtrl_);
	addRow("System Libs (comma-sep):", addSysLibsCtrl_);
	addRow("Extra CMake Args:", addCmakeArgsCtrl_);
	addRow("Provide Modes:", addModesCtrl_);

	sizer->Add(grid, 0, wxEXPAND | wxLEFT | wxRIGHT, 12);

	auto* modBox = new wxStaticBoxSizer(wxVERTICAL, scroll, "Optional Module Integration");
	addModuleCheck_ = new wxCheckBox(scroll, wxID_ANY, "Also create modules/<id>/module.json so it appears in App Creator -> Modules");
	modBox->Add(addModuleCheck_, 0, wxALL, 6);
	auto* mgrid = new wxFlexGridSizer(2, 6, 10);
	mgrid->AddGrowableCol(1, 1);
	addModCatCtrl_ = new wxTextCtrl(scroll, wxID_ANY, "Third-Party");
	addModDescCtrl_ = new wxTextCtrl(scroll, wxID_ANY);
	mgrid->Add(new wxStaticText(scroll, wxID_ANY, "Category:"), 0, wxALIGN_CENTER_VERTICAL);
	mgrid->Add(addModCatCtrl_, 1, wxEXPAND);
	mgrid->Add(new wxStaticText(scroll, wxID_ANY, "Description:"), 0, wxALIGN_CENTER_VERTICAL);
	mgrid->Add(addModDescCtrl_, 1, wxEXPAND);
	modBox->Add(mgrid, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
	sizer->Add(modBox, 0, wxEXPAND | wxALL, 12);

	auto* saveBtn = new wxButton(scroll, wxID_ANY, "Save Library && Reload Catalog");
	sizer->Add(saveBtn, 0, wxALIGN_RIGHT | wxRIGHT | wxBOTTOM, 12);

	addIdCtrl_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
		const std::string id = trimAscii(addIdCtrl_->GetValue().ToStdString());
		if (!addEnvEdited_) {
			addEnvCtrl_->ChangeValue(id.empty() ? "" : ("VC_" + toUpperAscii(id)));
		}
		if (!addFolderEdited_) {
			addFolderCtrl_->ChangeValue(wxString::FromUTF8(id));
		}
	});
	addEnvCtrl_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { addEnvEdited_ = true; });
	addFolderCtrl_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { addFolderEdited_ = true; });
	saveBtn->Bind(wxEVT_BUTTON, &DependencyDoctorPanel::onSaveNewLibrary, this);

	scroll->SetSizer(sizer);
	return scroll;
}

wxPanel* DependencyDoctorPanel::createLogPane(wxWindow* parent) {
	auto* pane = new wxPanel(parent);
	auto* sizer = new wxBoxSizer(wxVERTICAL);

	auto* hdr = new wxBoxSizer(wxHORIZONTAL);
	hdr->Add(new wxStaticText(pane, wxID_ANY, "Doctor Terminal / Log"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
	batchProgressBar_ = new wxGauge(pane, wxID_ANY, 1000, wxDefaultPosition, wxSize(190, 14));
	batchProgressBar_->SetValue(0);
	batchProgressLbl_ = new wxStaticText(pane, wxID_ANY, "Idle");
	hdr->Add(batchProgressBar_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
	hdr->Add(batchProgressLbl_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
	trackLogBtn_ = new wxToggleButton(pane, wxID_ANY, "Track Last");
	trackLogBtn_->SetValue(true);
	auto* clearBtn = new wxButton(pane, wxID_ANY, "Clear");
	detachLogBtn_ = new wxButton(pane, wxID_ANY, "Detach to Tab");
	hdr->Add(trackLogBtn_, 0, wxRIGHT, 6);
	hdr->Add(clearBtn, 0, wxRIGHT, 6);
	hdr->Add(detachLogBtn_, 0);
	sizer->Add(hdr, 0, wxEXPAND | wxALL, 4);
	Bind(wxEVT_TIMER, [this](wxTimerEvent&) { updateBatchProgressUi(); }, batchProgressTimer_.GetId());

	logCtrl_ = new wxTextCtrl(pane, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
		wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2);
	wxFont mono(9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
	logCtrl_->SetFont(mono);
	sizer->Add(logCtrl_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 4);

	auto pauseTracking = [this]() {
		if (!trackLastLog_) return;
		trackLastLog_ = false;
		if (trackLogBtn_) trackLogBtn_->SetValue(false);
	};
	logCtrl_->Bind(wxEVT_SET_FOCUS, [pauseTracking](wxFocusEvent& evt) {
		pauseTracking();
		evt.Skip();
	});
	logCtrl_->Bind(wxEVT_LEFT_DOWN, [pauseTracking](wxMouseEvent& evt) {
		pauseTracking();
		evt.Skip();
	});
	logCtrl_->Bind(wxEVT_MOUSEWHEEL, [pauseTracking](wxMouseEvent& evt) {
		pauseTracking();
		evt.Skip();
	});
	logCtrl_->Bind(wxEVT_SCROLLWIN_THUMBTRACK, [pauseTracking](wxScrollWinEvent& evt) {
		pauseTracking();
		evt.Skip();
	});

	trackLogBtn_->Bind(wxEVT_TOGGLEBUTTON, [this](wxCommandEvent&) {
		trackLastLog_ = trackLogBtn_->GetValue();
		if (trackLastLog_ && logCtrl_) {
			logCtrl_->ShowPosition(logCtrl_->GetLastPosition());
		}
	});
	clearBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		if (logCtrl_) logCtrl_->Clear();
	});
	detachLogBtn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		if (logDetached_ || !logPane_ || !cb_.onDetachLogRequested) return;
		logDetached_ = true;
		splitter_->Unsplit(logPane_);
		detachLogBtn_->Hide();
		logPane_->Layout();
		cb_.onDetachLogRequested(logPane_);
	});

	pane->SetSizer(sizer);
	return pane;
}

void DependencyDoctorPanel::reattachLogPane() {
	if (!logDetached_ || !logPane_ || !splitter_) return;
	logDetached_ = false;
	logPane_->Reparent(splitter_);
	logPane_->Show();
	if (detachLogBtn_) detachLogBtn_->Show();
	logPane_->Layout();
	splitter_->SplitHorizontally(subNotebook_, logPane_, -210);
	splitter_->Layout();
}

void DependencyDoctorPanel::setCatalog(const Engine::Catalog& catalog) {
	catalog_ = catalog;
	scanAll();
}

void DependencyDoctorPanel::setLibsRoot(const std::string& path) {
	if (libsRootCtrl_) libsRootCtrl_->ChangeValue(wxString::FromUTF8(path));
}

std::string DependencyDoctorPanel::libsRoot() const {
	std::string r = libsRootCtrl_ ? trimAscii(libsRootCtrl_->GetValue().ToStdString()) : "";
	while (r.size() > 1 && (r.back() == '\\' || r.back() == '/')) r.pop_back();
	return r;
}

void DependencyDoctorPanel::setPrebuildsRoot(const std::string& path) {
	if (prebuildsRootCtrl_) prebuildsRootCtrl_->ChangeValue(wxString::FromUTF8(path));
}

std::string DependencyDoctorPanel::prebuildsRoot() const {
	std::string r = prebuildsRootCtrl_ ? trimAscii(prebuildsRootCtrl_->GetValue().ToStdString()) : "";
	while (r.size() > 1 && (r.back() == '\\' || r.back() == '/')) r.pop_back();
	return r;
}

std::string DependencyDoctorPanel::effectivePrebuildsRoot() const {
	const std::string custom = prebuildsRoot();
	if (!custom.empty()) return custom;
	const std::string lr = libsRoot();
	if (lr.empty()) return "";
	return (fs::path(lr) / "preBuilds").string();
}

void DependencyDoctorPanel::applyTheme(bool isDark, const wxColour& winBg, const wxColour& ctrlBg, const wxColour& fg, const wxColour& accent) {
	isDark_ = isDark;
	accentColor_ = accent;
	logBg_ = isDark ? wxColour(18, 22, 28) : wxColour(250, 251, 253);
	logFg_ = fg;
	if (logCtrl_) {
		logCtrl_->SetBackgroundColour(logBg_);
		logCtrl_->SetForegroundColour(logFg_);
		logCtrl_->Refresh();
	}
	(void)winBg;
	(void)ctrlBg;
}

void DependencyDoctorPanel::appendLogLine(const std::string& line, int level) {
	if (!logCtrl_) return;
	const int effLevel = (level != 0) ? level : classifyLogLine(line);
	wxColour col = logFg_.IsOk() ? logFg_ : (isDark_ ? wxColour(225, 230, 238) : wxColour(24, 28, 36));
	if (effLevel == 4) col = isDark_ ? wxColour(248, 113, 113) : wxColour(190, 30, 30);
	else if (effLevel == 3) col = isDark_ ? wxColour(251, 191, 36) : wxColour(175, 105, 0);
	else if (effLevel == 2) col = isDark_ ? wxColour(74, 222, 128) : wxColour(22, 130, 58);
	else if (effLevel == 1) col = accentColor_;

	if (trackLastLog_) {
		logCtrl_->SetDefaultStyle(wxTextAttr(col));
		logCtrl_->AppendText(wxString::FromUTF8(line + "\n"));
	}
	else {
		logCtrl_->Freeze();
		long selFrom = 0, selTo = 0;
		logCtrl_->GetSelection(&selFrom, &selTo);
#ifdef _WIN32
		HWND hwnd = reinterpret_cast<HWND>(logCtrl_->GetHWND());
		const int firstVis = hwnd ? static_cast<int>(SendMessageW(hwnd, EM_GETFIRSTVISIBLELINE, 0, 0)) : 0;
#endif
		logCtrl_->SetDefaultStyle(wxTextAttr(col));
		logCtrl_->AppendText(wxString::FromUTF8(line + "\n"));
		logCtrl_->SetSelection(selFrom, selTo);
#ifdef _WIN32
		if (hwnd) {
			const int curVis = static_cast<int>(SendMessageW(hwnd, EM_GETFIRSTVISIBLELINE, 0, 0));
			if (curVis != firstVis) {
				SendMessageW(hwnd, EM_LINESCROLL, 0, static_cast<LPARAM>(firstVis - curVis));
			}
		}
#endif
		logCtrl_->Thaw();
	}
}

void DependencyDoctorPanel::refreshAdminStatus() {
	const bool admin = isProcessElevated();
	if (adminStatusLbl_) {
		if (admin) {
			adminStatusLbl_->SetLabel("Administrator: Global (HKLM) and User (HKCU) env vars available.");
			adminStatusLbl_->SetForegroundColour(isDark_ ? wxColour(74, 222, 128) : wxColour(20, 120, 50));
		}
		else {
			adminStatusLbl_->SetLabel("Standard User: Global (HKLM) requires Admin; User (HKCU) env vars available.");
			adminStatusLbl_->SetForegroundColour(isDark_ ? wxColour(251, 191, 36) : wxColour(175, 100, 0));
		}
	}
	if (elevateBtn_) elevateBtn_->Show(!admin);
	Layout();
}

DependencyDoctorPanel::LibRowState DependencyDoctorPanel::inspectLibrary(const Engine::Library& lib) const {
	LibRowState st;
	st.id = lib.id;
	st.envVar = lib.envVar;
	if (!lib.envVar.empty()) {
		st.globalVal = readRegistryEnv(true, lib.envVar);
		st.userVal = readRegistryEnv(false, lib.envVar);
	}

	const std::string preRoot = effectivePrebuildsRoot();
#ifdef _WIN32
	const bool isDefaultTc = (toolchain_ == "msvc");
#else
	const bool isDefaultTc = (toolchain_ == "gcc");
#endif
	// Built libraries of other toolchains live in <root>_<toolchain>; sources live in PreBuilds Root.
	const std::string outRoot = effectiveLibsRoot();
	std::error_code ec;

	// Check preBuilds/<id> for downloaded git repo
	if (!preRoot.empty()) {
		const fs::path preDir = fs::path(preRoot) / lib.id;
		if (fs::is_directory(preDir, ec)) {
			st.downloaded = true;
			const fs::path verFile = preDir / ".git" / "HEAD";
			if (fs::exists(verFile, ec)) {
				st.localVer = "git";
			}
		}
	}

	// Find installed/built folder in LibsRoot or env var
	std::string diskDir;
	if (!outRoot.empty()) {
		for (const auto& cand : candidateFoldersForLib(lib)) {
			const fs::path p = fs::path(outRoot) / cand;
			if (fs::is_directory(p, ec)) {
				diskDir = p.string();
				break;
			}
		}
	}

	std::string activeDir;
	// The VC_* env vars point at default-toolchain builds (msvc on Windows, gcc on Linux).
	if (isDefaultTc && !st.globalVal.empty() && fs::is_directory(st.globalVal, ec)) activeDir = st.globalVal;
	else if (isDefaultTc && !st.userVal.empty() && fs::is_directory(st.userVal, ec)) activeDir = st.userVal;
	else activeDir = diskDir;

	st.resolvedDir = !diskDir.empty() ? diskDir : activeDir;
	std::string archNote;
	if (!activeDir.empty()) {
		const fs::path incPath = fs::path(activeDir) / (lib.includeDir.empty() ? "include" : lib.includeDir);
		const bool hasInc = fs::is_directory(incPath, ec) || fs::is_directory(fs::path(activeDir) / "include", ec)
			|| hasAnyFileWithExt(activeDir, ".h") || hasAnyFileWithExt(activeDir, ".hpp");
		const bool isHeaderOnly = (lib.buildType == "header-only") || (lib.libs.empty() && lib.dlls.empty());
#ifdef _WIN32
		const bool hasLibs = isHeaderOnly || hasAnyFileWithExt(activeDir, isDefaultTc ? ".lib" : ".a");
#else
		const bool hasLibs = isHeaderOnly || hasAnyFileWithExt(activeDir, ".a") || hasAnyFileWithExt(activeDir, ".so");
#endif
		st.built = hasInc && hasLibs;
		if (!st.downloaded && hasInc) st.downloaded = true;
#ifdef _WIN32
		if (isDefaultTc && st.built) {
			archNote = isHeaderOnly ? "Header-only x64+x86" : probeMsvcArchSummary(activeDir, lib.x64Only);
		}
#endif
	}

	if (st.localVer.empty()) st.localVer = lib.version.empty() ? "-" : lib.version;

	if (!isDefaultTc) {
		if (st.built) st.status = "Built (" + toolchain_ + ")";
		else if (st.downloaded) st.status = "Downloaded (Not built for " + toolchain_ + ")";
		else st.status = "Not installed";
	}
	else if (st.built && (!st.globalVal.empty() || !st.userVal.empty())) {
		st.status = archNote.empty() ? "OK" : ("OK [" + archNote + "]");
	}
	else if (st.built) {
		st.status = archNote.empty() ? "Built (Env var unset)" : ("Built (Env var unset) [" + archNote + "]");
	}
	else if (st.downloaded) {
		st.status = "Downloaded (Not built)";
	}
	else if (!st.globalVal.empty() || !st.userVal.empty()) {
		st.status = "Env var set (folder missing)";
	}
	else {
		st.status = "Not installed";
	}
	return st;
}

void DependencyDoctorPanel::scanAll() {
	rows_.clear();
	for (const auto& [id, lib] : catalog_.libraries) {
		rows_.push_back(inspectLibrary(lib));
	}
	populateTable();
	appendLogLine("[OK] Scanned " + std::to_string(rows_.size()) + " libraries in \"" + effectiveLibsRoot() + "\""
		+ (isDefaultToolchain(toolchain_) ? std::string() : " (toolchain " + toolchain_ + ")") + ".", 2);
	if (toolchain_ == "msvc") {
		appendLogLine("[NOTE] x64/x86 check verifies at least one .lib/.dll file exists in each Release/Debug lib/dll folder (heuristic: 'probably OK', not a full symbol/ABI guarantee).", 0);
	}
}

void DependencyDoctorPanel::populateTable() {
	if (!table_) return;
	table_->DeleteAllItems();
	for (const auto& r : rows_) {
		wxVector<wxVariant> cols;
		cols.push_back(wxVariant(wxString::FromUTF8(r.id)));
		cols.push_back(wxVariant(!r.downloaded));
		cols.push_back(wxVariant(r.downloaded && !r.built));
		cols.push_back(wxVariant(wxString::FromUTF8(r.downloaded ? "Yes" : "No")));
		cols.push_back(wxVariant(wxString::FromUTF8(r.built ? "Yes" : "No")));
		cols.push_back(wxVariant(wxString::FromUTF8(r.envVar.empty() ? "-" : r.envVar)));

		std::string scope = "Unset";
		if (!r.globalVal.empty() && !r.userVal.empty()) scope = "Global+User";
		else if (!r.globalVal.empty()) scope = "Global";
		else if (!r.userVal.empty()) scope = "User";
		cols.push_back(wxVariant(wxString::FromUTF8(scope)));

		cols.push_back(wxVariant(wxString::FromUTF8(r.localVer.empty() ? "-" : r.localVer)));
		cols.push_back(wxVariant(wxString::FromUTF8(r.remoteVer.empty() ? "-" : r.remoteVer)));
		cols.push_back(wxVariant(wxString::FromUTF8(r.status)));
		table_->AppendItem(cols);
	}
}

void DependencyDoctorPanel::onBrowseLibsRoot(wxCommandEvent&) {
	wxDirDialog dlg(this, "Select C++ Libraries Root Folder", wxString::FromUTF8(libsRoot()));
	if (dlg.ShowModal() != wxID_OK) return;
	const std::string chosen = dlg.GetPath().ToStdString();
	setLibsRoot(chosen);
	if (cb_.onLibsRootChanged) cb_.onLibsRootChanged(chosen);
	scanAll();
}

void DependencyDoctorPanel::onBrowsePrebuildsRoot(wxCommandEvent&) {
	const std::string cur = effectivePrebuildsRoot();
	wxDirDialog dlg(this, "Select PreBuilds Source/Build Folder", wxString::FromUTF8(cur));
	if (dlg.ShowModal() != wxID_OK) return;
	const std::string chosen = dlg.GetPath().ToStdString();
	setPrebuildsRoot(chosen);
	if (cb_.onPrebuildsRootChanged) cb_.onPrebuildsRootChanged(chosen);
	scanAll();
}

void DependencyDoctorPanel::onScanClicked(wxCommandEvent&) {
	if (cb_.onLibsRootChanged) cb_.onLibsRootChanged(libsRoot());
	if (cb_.onPrebuildsRootChanged) cb_.onPrebuildsRootChanged(prebuildsRoot());
	scanAll();
}

void DependencyDoctorPanel::onSelectAllDl(wxCommandEvent&) {
	if (!table_) return;
	const unsigned int n = table_->GetItemCount();
	bool anyUnchecked = false;
	for (unsigned int i = 0; i < n; ++i) {
		if (!table_->GetToggleValue(i, 1)) { anyUnchecked = true; break; }
	}
	for (unsigned int i = 0; i < n; ++i) table_->SetToggleValue(anyUnchecked, i, 1);
}

void DependencyDoctorPanel::onSelectAllBuild(wxCommandEvent&) {
	if (!table_) return;
	const unsigned int n = table_->GetItemCount();
	bool anyUnchecked = false;
	for (unsigned int i = 0; i < n; ++i) {
		if (!table_->GetToggleValue(i, 2)) { anyUnchecked = true; break; }
	}
	for (unsigned int i = 0; i < n; ++i) table_->SetToggleValue(anyUnchecked, i, 2);
}

void DependencyDoctorPanel::onCheckVersionsClicked(wxCommandEvent&) {
	std::vector<std::string> ids;
	for (const auto& r : rows_) ids.push_back(r.id);
	runVersionCheck(ids);
}

void DependencyDoctorPanel::onDownloadSelectedClicked(wxCommandEvent&) {
	if (!table_) return;
	std::vector<std::string> ids;
	for (int i = 0; i < table_->GetItemCount(); ++i) {
		if (table_->GetToggleValue(static_cast<unsigned int>(i), 1)) ids.push_back(rows_[static_cast<size_t>(i)].id);
	}
	if (ids.empty()) {
		wxMessageBox("No libraries checked in the DL column.", "Dependency Doctor", wxOK | wxICON_INFORMATION, this);
		return;
	}
	runBatchTasks(ids, true, false, false);
}

void DependencyDoctorPanel::onBuildSelectedClicked(wxCommandEvent&) {
	if (!table_) return;
	std::vector<std::string> ids;
	for (int i = 0; i < table_->GetItemCount(); ++i) {
		if (table_->GetToggleValue(static_cast<unsigned int>(i), 2)) ids.push_back(rows_[static_cast<size_t>(i)].id);
	}
	if (ids.empty()) {
		wxMessageBox("No libraries checked in the Build column.", "Dependency Doctor", wxOK | wxICON_INFORMATION, this);
		return;
	}
	runBatchTasks(ids, false, true, false);
}

void DependencyDoctorPanel::onApplyEnvVarsClicked(wxCommandEvent&) {
	std::vector<std::string> ids;
	for (const auto& r : rows_) {
		if (!r.envVar.empty() && !r.resolvedDir.empty()) ids.push_back(r.id);
	}
	applyEnvVarsForLibs(ids);
}

void DependencyDoctorPanel::onContextMenu(wxDataViewEvent& evt) {
	if (!table_) return;
	const int row = table_->ItemToRow(evt.GetItem());
	const bool hasRow = (row != wxNOT_FOUND && static_cast<size_t>(row) < rows_.size());
	const std::string libId = hasRow ? rows_[static_cast<size_t>(row)].id : std::string();

	wxMenu menu;
	enum {
		idVer = 1001, idDl, idBuildResume, idBuildForce, idUpdate, idEnv, idOpenDir, idOpenUrl,
		idSelAllDl, idDeselAllDl, idSelAllBuild, idDeselAllBuild, idSelAllBoth, idDeselAllBoth
	};
	if (hasRow) {
		menu.Append(idVer, "Check Version (Git)");
		menu.Append(idDl, "Download / Pull");
		menu.Append(idBuildResume, "Build Missing / Resume");
		menu.Append(idBuildForce, "Force Rebuild (Clean)");
		menu.Append(idUpdate, "Update (Pull + Rebuild)");
		menu.AppendSeparator();
		menu.Append(idEnv, "Set Env Var (Selected Scope)");
		menu.Append(idOpenDir, "Open Folder");
		menu.Append(idOpenUrl, "Open GitHub / URL");
		menu.AppendSeparator();
	}
	menu.Append(idSelAllDl, "Select All for Download");
	menu.Append(idDeselAllDl, "Deselect All for Download");
	menu.Append(idSelAllBuild, "Select All for Build");
	menu.Append(idDeselAllBuild, "Deselect All for Build");
	menu.AppendSeparator();
	menu.Append(idSelAllBoth, "Select All (Download + Build)");
	menu.Append(idDeselAllBoth, "Deselect All (Download + Build)");

	const int sel = GetPopupMenuSelectionFromUser(menu);
	const unsigned int count = table_->GetItemCount();
	if (sel == idVer && hasRow) runVersionCheck({ libId });
	else if (sel == idDl && hasRow) runBatchTasks({ libId }, true, false, true);
	else if (sel == idBuildResume && hasRow) runBatchTasks({ libId }, false, true, false);
	else if (sel == idBuildForce && hasRow) runBatchTasks({ libId }, false, true, true);
	else if (sel == idUpdate && hasRow) runBatchTasks({ libId }, true, true, true);
	else if (sel == idEnv && hasRow) applyEnvVarsForLibs({ libId });
	else if (sel == idOpenDir && hasRow) {
		const std::string dir = rows_[static_cast<size_t>(row)].resolvedDir;
		if (!dir.empty()) wxLaunchDefaultApplication(wxString::FromUTF8(dir));
	}
	else if (sel == idOpenUrl && hasRow) {
		const auto* lib = catalog_.library(libId);
		if (lib && !lib->url.empty()) wxLaunchDefaultBrowser(wxString::FromUTF8(lib->url));
	}
	else if (sel == idSelAllDl) {
		for (unsigned int i = 0; i < count; ++i) table_->SetToggleValue(true, i, 1);
	}
	else if (sel == idDeselAllDl) {
		for (unsigned int i = 0; i < count; ++i) table_->SetToggleValue(false, i, 1);
	}
	else if (sel == idSelAllBuild) {
		for (unsigned int i = 0; i < count; ++i) table_->SetToggleValue(true, i, 2);
	}
	else if (sel == idDeselAllBuild) {
		for (unsigned int i = 0; i < count; ++i) table_->SetToggleValue(false, i, 2);
	}
	else if (sel == idSelAllBoth) {
		for (unsigned int i = 0; i < count; ++i) {
			table_->SetToggleValue(true, i, 1);
			table_->SetToggleValue(true, i, 2);
		}
	}
	else if (sel == idDeselAllBoth) {
		for (unsigned int i = 0; i < count; ++i) {
			table_->SetToggleValue(false, i, 1);
			table_->SetToggleValue(false, i, 2);
		}
	}
}

void DependencyDoctorPanel::onSaveNewLibrary(wxCommandEvent&) {
	Engine::Library lib;
	lib.id = trimAscii(addIdCtrl_->GetValue().ToStdString());
	lib.name = trimAscii(addNameCtrl_->GetValue().ToStdString());
	lib.version = trimAscii(addVerCtrl_->GetValue().ToStdString());
	lib.license = trimAscii(addLicenseCtrl_->GetValue().ToStdString());
	lib.url = trimAscii(addUrlCtrl_->GetValue().ToStdString());
	lib.envVar = trimAscii(addEnvCtrl_->GetValue().ToStdString());
	lib.folder = trimAscii(addFolderCtrl_->GetValue().ToStdString());
	lib.includeDir = trimAscii(addIncCtrl_->GetValue().ToStdString());
	lib.libDir = trimAscii(addLibDirCtrl_->GetValue().ToStdString());
	lib.buildType = addBuildTypeChoice_->GetStringSelection().ToStdString();
	lib.defaultLink = addLinkChoice_->GetStringSelection().ToStdString();
	lib.libs = splitCommaList(addLibsCtrl_->GetValue().ToStdString());
	lib.systemLibs = splitCommaList(addSysLibsCtrl_->GetValue().ToStdString());
	lib.cmakeArgs = trimAscii(addCmakeArgsCtrl_->GetValue().ToStdString());

	for (const auto& m : splitCommaList(addModesCtrl_->GetValue().ToStdString())) {
		Engine::ProvideMode pm = Engine::ProvideMode::EnvVarExisting;
		if (!Engine::ParseProvideMode(m, pm)) {
			wxMessageBox("Unknown provide mode: " + wxString::FromUTF8(m), "Add Library", wxOK | wxICON_ERROR, this);
			return;
		}
		lib.modes.push_back(pm);
	}

	std::string reason;
	if (!Engine::SaveLibraryJson(root_, lib, reason)) {
		wxMessageBox(wxString::FromUTF8(reason), "Save Library", wxOK | wxICON_ERROR, this);
		return;
	}

	if (addModuleCheck_ && addModuleCheck_->GetValue()) {
		Engine::Module mod;
		mod.id = lib.id;
		mod.name = lib.name;
		mod.category = trimAscii(addModCatCtrl_->GetValue().ToStdString());
		mod.description = trimAscii(addModDescCtrl_->GetValue().ToStdString());
		mod.selectedByDefault = false;
		mod.libraries.push_back(lib.id);
		mod.defines.push_back("APP_WITH_" + toUpperAscii(lib.id));
		if (!Engine::SaveModuleJson(root_, mod, reason)) {
			wxMessageBox("Saved library JSON, but module.json failed: " + wxString::FromUTF8(reason),
				"Save Module", wxOK | wxICON_WARNING, this);
		}
	}

	appendLogLine("[OK] Saved libraries/" + lib.id + ".json and reloaded catalog.", 2);
	if (cb_.onCatalogReloadRequested) cb_.onCatalogReloadRequested();
	subNotebook_->SetSelection(0);
}

void DependencyDoctorPanel::applyEnvVarsForLibs(const std::vector<std::string>& libIds) {
	const bool machineScope = (envScopeChoice_ && envScopeChoice_->GetSelection() == 1);
	if (machineScope && !isProcessElevated()) {
		const int res = wxMessageBox(
			"Global (HKLM) environment variables require Administrator privileges.\n\n"
			"Choose YES to write User (HKCU) environment variables instead, or NO to cancel.",
			"Elevation Required", wxYES_NO | wxICON_WARNING, this);
		if (res != wxYES) return;
	}
	const bool effectiveMachine = machineScope && isProcessElevated();
	int applied = 0;
	for (const auto& id : libIds) {
		const auto it = std::find_if(rows_.begin(), rows_.end(), [&](const LibRowState& r) { return r.id == id; });
		if (it == rows_.end() || it->envVar.empty() || it->resolvedDir.empty()) continue;
		std::string err;
		if (writeRegistryEnv(effectiveMachine, it->envVar, it->resolvedDir, err)) {
			appendLogLine("[SET] (" + std::string(effectiveMachine ? "Global" : "User") + ") "
				+ it->envVar + " = " + it->resolvedDir, 2);
			++applied;
		}
		else {
			appendLogLine("[ERROR] Failed to set " + it->envVar + ": " + err, 4);
		}
	}
	if (applied > 0) scanAll();
}

void DependencyDoctorPanel::runVersionCheck(const std::vector<std::string>& libIds) {
	if (running_.load()) {
		wxMessageBox("Another task is currently running.", "Dependency Doctor", wxOK | wxICON_INFORMATION, this);
		return;
	}
	if (worker_.joinable()) worker_.join();
	cancelRequested_ = false;
	setBusy(true);
	const std::string rootDir = libsRoot();
	const std::string preRoot = effectivePrebuildsRoot();

	worker_ = std::thread([this, libIds, rootDir, preRoot]() {
		for (const auto& id : libIds) {
			if (cancelRequested_.load()) break;
			const auto* lib = catalog_.library(id);
			if (!lib) continue;

			std::string localVer;
			const fs::path preDir = fs::path(preRoot) / id;
			std::error_code ec;
			if (fs::is_directory(preDir / ".git", ec)) {
				std::string out;
				if (runCommandStreaming("git -C \"" + preDir.string() + "\" describe --tags --always", rootDir, &out) == 0) {
					localVer = trimAscii(out);
				}
			}

			if (cancelRequested_.load()) break;

			std::string remoteVer;
			if (!lib->url.empty() && lib->url.find("github.com") != std::string::npos) {
				std::string out;
				const std::string cmd = "git ls-remote --tags --sort=-v:refname \"" + lib->url + "\"";
				if (runCommandStreaming(cmd, rootDir, &out) == 0) {
					std::stringstream ss(out);
					std::string line;
					while (std::getline(ss, line)) {
						const size_t pos = line.find("refs/tags/");
						if (pos == std::string::npos) continue;
						std::string tag = trimAscii(line.substr(pos + 10));
						if (tag.size() > 3 && tag.substr(tag.size() - 3) == "^{}") continue;
						remoteVer = tag;
						break;
					}
				}
			}

			CallAfter([this, id, localVer, remoteVer]() {
				for (size_t i = 0; i < rows_.size(); ++i) {
					if (rows_[i].id != id) continue;
					if (!localVer.empty()) rows_[i].localVer = localVer;
					if (!remoteVer.empty()) rows_[i].remoteVer = remoteVer;
					if (!localVer.empty() && !remoteVer.empty() && localVer != remoteVer) {
						rows_[i].status = "Update available (" + remoteVer + ")";
					}
					break;
				}
				populateTable();
			});
		}
		const bool aborted = cancelRequested_.load();
		CallAfter([this, aborted]() {
			appendLogLine(aborted ? "[WARN] Version check aborted by user." : "[OK] Version check finished.", aborted ? 3 : 2);
			setBusy(false);
		});
	});
}

int DependencyDoctorPanel::selectedCpuPercent() const {
	if (!cpuLimitChoice_) return 50;
	switch (cpuLimitChoice_->GetSelection()) {
		case 0: return 100;
		case 1: return 75;
		case 2: return 50;
		case 3: return 25;
		case 4: return 1;
		default: return 50;
	}
}

int DependencyDoctorPanel::selectedBuildJobs() const {
	const int pct = selectedCpuPercent();
	if (pct == 1) return 1;
	const unsigned int hw = (std::max)(1u, std::thread::hardware_concurrency());
	const int jobs = static_cast<int>((hw * static_cast<unsigned int>(pct) + 50u) / 100u);
	return (std::max)(1, jobs);
}

void DependencyDoctorPanel::runBatchTasks(const std::vector<std::string>& libIds, bool doDownload, bool doBuild, bool force) {
	if (running_.load()) {
		wxMessageBox("Another task is currently running.", "Dependency Doctor", wxOK | wxICON_INFORMATION, this);
		return;
	}
	if (worker_.joinable()) worker_.join();
	cancelRequested_ = false;
	const std::string rootDir = libsRoot();
	const std::string preRoot = effectivePrebuildsRoot();
	const std::string outRoot = effectiveLibsRoot();
	const std::string creatorRoot = root_;
	const std::string tcArg = toolchainArg();
	const int cpuPct = selectedCpuPercent();
	const int jobs = selectedBuildJobs();
	lowPriorityBuild_ = (cpuPct < 100);

	std::vector<int> itemWeights(libIds.size(), 1);
	int preDlQueued = 0, preBldQueued = 0, preSkipQueued = 0, preTotalUnits = 0;

	if (doBuild) {
		struct AnalysisState {
			std::mutex mu;
			std::string currentLib = "Starting...";
			int scannedCount = 0;
			int totalCount = 0;
			int dlQueued = 0;
			int bldQueued = 0;
			int skipQueued = 0;
			uint64_t totalFiles = 0;
			uint64_t totalBytes = 0;
			uint64_t existingObjs = 0;
			int builtConfigs = 0;
			int missingConfigs = 0;
			int totalUnits = 0;
			bool done = false;
			bool abortScan = false;
			std::vector<int> weights;
			std::chrono::steady_clock::time_point startTime = std::chrono::steady_clock::now();
		};
		auto st = std::make_shared<AnalysisState>();
		st->totalCount = static_cast<int>(libIds.size());
		st->weights.assign(libIds.size(), 1);

		wxDialog dlg(this, wxID_ANY, "Pre-Build Analysis", wxDefaultPosition, wxSize(540, 270),
			wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
		auto* ds = new wxBoxSizer(wxVERTICAL);
		auto* statusLbl = new wxStaticText(&dlg, wxID_ANY, "Scanning source files...");
		statusLbl->SetFont(statusLbl->GetFont().Bold());
		auto* gauge = new wxGauge(&dlg, wxID_ANY, (std::max)(1, st->totalCount), wxDefaultPosition, wxSize(-1, 16));
		auto* summaryLbl = new wxStaticText(&dlg, wxID_ANY, "Counting compilable source files (.c/.cc/.cpp/.cxx) and missing configs...");
		auto* elapsedLbl = new wxStaticText(&dlg, wxID_ANY, "Elapsed: 00:00");
		ds->Add(statusLbl, 0, wxEXPAND | wxALL, 10);
		ds->Add(gauge, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
		ds->Add(summaryLbl, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
		ds->Add(elapsedLbl, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
		auto* btnRow = new wxBoxSizer(wxHORIZONTAL);
		btnRow->AddStretchSpacer(1);
		auto* proceedBtn = new wxButton(&dlg, wxID_OK, "Proceed");
		auto* cancelBtn = new wxButton(&dlg, wxID_CANCEL, "Cancel");
		proceedBtn->Enable(false);
		btnRow->Add(proceedBtn, 0, wxRIGHT, 8);
		btnRow->Add(cancelBtn, 0);
		ds->Add(btnRow, 0, wxEXPAND | wxALL, 10);
		dlg.SetSizer(ds);

		std::thread scanThr([this, st, &libIds, doDownload, force, preRoot, outRoot]() {
			std::error_code ec;
			auto isCompilableExt = [](const fs::path& p) {
				std::string ext = p.extension().string();
				for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
				return ext == ".cpp" || ext == ".cc" || ext == ".c" || ext == ".cxx";
			};
			auto isSkipDir = [](const std::string& name) {
				std::string lo = name;
				for (char& c : lo) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
				return lo == ".git" || lo == "test" || lo == "tests" || lo == "testing"
					|| lo == "examples" || lo == "example" || lo == "doc" || lo == "docs"
					|| lo == "benchmark" || lo == "benchmarks"
					|| lo.rfind("_build", 0) == 0 || lo.rfind("_stage", 0) == 0;
			};

			for (size_t i = 0; i < libIds.size(); ++i) {
				if (st->abortScan) break;
				const auto* lib = catalog_.library(libIds[i]);
				if (!lib) continue;
				{
					std::lock_guard<std::mutex> lk(st->mu);
					st->currentLib = lib->id;
				}
				const LibRowState cur = inspectLibrary(*lib);
				int w = 0;
				if (doDownload && (!cur.downloaded || force)) {
					++st->dlQueued;
					w += 5;
				}
				const bool isPartial = (cur.status.find("partial") != std::string::npos)
					|| (cur.status.find("no x86") != std::string::npos)
					|| (cur.status.find("no x64") != std::string::npos)
					|| (lib->id == "ceres" && hasMixedCeresAbseil(outRoot));
				if (!cur.built || isPartial || force) {
					++st->bldQueued;
					const bool isHdr = (lib->buildType == "header-only") || (lib->libs.empty() && lib->dlls.empty());
					if (isHdr) {
						w += 2;
					} else {
						const fs::path srcDir = fs::path(preRoot) / (lib->folder.empty() ? lib->id : lib->folder);
						uint64_t libFiles = 0, libBytes = 0;
						if (fs::is_directory(srcDir, ec)) {
							for (fs::recursive_directory_iterator it(srcDir, fs::directory_options::skip_permission_denied, ec);
								it != fs::recursive_directory_iterator(); it.increment(ec)) {
								if (ec || st->abortScan) break;
								if (it->is_directory(ec)) {
									if (isSkipDir(it->path().filename().string())) it.disable_recursion_pending();
									continue;
								}
								if (it->is_regular_file(ec) && isCompilableExt(it->path())) {
									++libFiles;
									libBytes += static_cast<uint64_t>(it->file_size(ec));
								}
							}
						}
						if (libFiles == 0) libFiles = 20;
						const fs::path outDir = fs::path(outRoot) / (lib->folder.empty() ? lib->id : lib->folder);
						int missingCfg = 0;
						int builtCfg = 0;
						const char* archs[2] = { "x64", "x86" };
						const int nArch = lib->x64Only ? 1 : 2;
						for (int a = 0; a < nArch; ++a) {
							for (const char* cfg : { "Release", "Debug" }) {
								for (const char* kind : { "lib", "dll" }) {
									const fs::path d = outDir / archs[a] / cfg / kind;
									const bool hasLib = hasFileWithExtDirect(d, ".lib") || hasFileWithExtDirect(d, ".a");
									if (!force && hasLib) ++builtCfg;
									else ++missingCfg;
								}
							}
						}
						if (missingCfg == 0) missingCfg = 1;

						uint64_t libObjs = 0;
						if (!force) {
							const fs::path bldRoot = srcDir / "_build";
							if (fs::is_directory(bldRoot, ec)) {
								for (fs::recursive_directory_iterator it(bldRoot, fs::directory_options::skip_permission_denied, ec);
									it != fs::recursive_directory_iterator(); it.increment(ec)) {
									if (ec || st->abortScan) break;
									if (it->is_directory(ec)) {
										const std::string dn = it->path().filename().string();
										if (dn == "CMakeFiles" || dn.rfind("TryCompile", 0) == 0) {
											it.disable_recursion_pending();
										}
										continue;
									}
									if (it->is_regular_file(ec)) {
										std::string ext = it->path().extension().string();
										for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
										if (ext == ".obj" || ext == ".o") ++libObjs;
									}
								}
							}
						}

						st->totalFiles += libFiles;
						st->totalBytes += libBytes;
						st->builtConfigs += builtCfg;
						st->missingConfigs += missingCfg;
						st->existingObjs += libObjs;

						const uint64_t rawTasks = libFiles * static_cast<uint64_t>(missingCfg);
						const uint64_t remTasks = (rawTasks > libObjs) ? (rawTasks - libObjs) : static_cast<uint64_t>(missingCfg);
						w += static_cast<int>((std::min<uint64_t>)(500000, remTasks));
					}
				} else {
					++st->skipQueued;
					w = 1;
				}
				st->weights[i] = (std::max)(1, w);
				st->totalUnits += st->weights[i];
				{
					std::lock_guard<std::mutex> lk(st->mu);
					st->scannedCount = static_cast<int>(i + 1);
				}
			}
			{
				std::lock_guard<std::mutex> lk(st->mu);
				st->done = true;
			}
		});

		wxTimer scanTimer(&dlg);
		auto updateDlg = [&]() {
			std::string curLib;
			int scanned = 0;
			bool done = false;
			uint64_t files = 0, bytes = 0, objs = 0;
			int dlq = 0, bldq = 0, skq = 0, builtC = 0, missC = 0, units = 0;
			{
				std::lock_guard<std::mutex> lk(st->mu);
				curLib = st->currentLib;
				scanned = st->scannedCount;
				done = st->done;
				files = st->totalFiles;
				bytes = st->totalBytes;
				objs = st->existingObjs;
				dlq = st->dlQueued;
				bldq = st->bldQueued;
				skq = st->skipQueued;
				builtC = st->builtConfigs;
				missC = st->missingConfigs;
				units = st->totalUnits;
			}
			const auto sec = std::chrono::duration_cast<std::chrono::seconds>(
				std::chrono::steady_clock::now() - st->startTime).count();
			elapsedLbl->SetLabel(wxString::Format("Elapsed: %02lld:%02lld", sec / 60, sec % 60));
			gauge->SetValue((std::min)(gauge->GetRange(), scanned));
			const double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
			if (!done) {
				statusLbl->SetLabel(wxString::Format("Analyzing (%d/%d): %s",
					scanned, st->totalCount, wxString::FromUTF8(curLib)));
				summaryLbl->SetLabel(wxString::Format(
					"Found %llu source files (%.2f MB), %llu existing .obj so far...",
					static_cast<unsigned long long>(files), mb, static_cast<unsigned long long>(objs)));
			} else {
				scanTimer.Stop();
				statusLbl->SetLabel("Analysis complete. Ready to proceed?");
				summaryLbl->SetLabel(wxString::Format(
					"Queued: %d to build, %d to download, %d already ready.\n"
					"Configs: %d already built, %d missing | Sources: %llu files (%.2f MB)\n"
					"Existing .obj in _build: %llu | Remaining compiler tasks: %d",
					bldq, dlq, skq, builtC, missC,
					static_cast<unsigned long long>(files), mb,
					static_cast<unsigned long long>(objs), units));
				proceedBtn->Enable(true);
				proceedBtn->SetDefault();
			}
		};
		dlg.Bind(wxEVT_TIMER, [&](wxTimerEvent&) { updateDlg(); }, scanTimer.GetId());
		scanTimer.Start(100);
		const int rc = dlg.ShowModal();
		scanTimer.Stop();
		st->abortScan = true;
		if (scanThr.joinable()) scanThr.join();
		if (rc != wxID_OK) {
			appendLogLine("[INFO] Pre-build analysis cancelled by user.", 0);
			return;
		}
		itemWeights = std::move(st->weights);
		preDlQueued = st->dlQueued;
		preBldQueued = st->bldQueued;
		preSkipQueued = st->skipQueued;
		preTotalUnits = (std::max)(1, st->totalUnits);
		appendLogLine("[PRE-ANALYSIS] " + std::to_string(libIds.size()) + " library(s): "
			+ std::to_string(preDlQueued) + " to download, "
			+ std::to_string(preBldQueued) + " to build, "
			+ std::to_string(preSkipQueued) + " ready | "
			+ std::to_string(st->totalFiles) + " source files (~"
			+ std::to_string(preTotalUnits) + " compiler tasks).", 0);
	}

	setBusy(true);
	batchStartTime_ = std::chrono::steady_clock::now();
	batchTotalItems_ = static_cast<int>(libIds.size());
	batchDoneItems_ = 0;
	batchTotalUnits_ = doBuild ? preTotalUnits : static_cast<int>((std::max<size_t>)(1, libIds.size()));
	batchDoneUnits_ = 0;
	{
		std::lock_guard<std::mutex> lk(batchStageMu_);
		batchStageLabel_ = doBuild ? "Starting..." : "Downloading...";
	}
	updateBatchProgressUi();
	batchProgressTimer_.Start(1000);

	worker_ = std::thread([this, libIds, itemWeights, doDownload, doBuild, force, rootDir, preRoot, outRoot, creatorRoot, tcArg, cpuPct, jobs]() {
		std::error_code ec;
		if (!preRoot.empty()) fs::create_directories(fs::path(preRoot), ec);
		if (doBuild) {
			CallAfter([this, cpuPct, jobs]() {
				appendLogLine("[INFO] Build CPU limit: " + (cpuPct == 1 ? std::string("1 Core") : (std::to_string(cpuPct) + "%"))
					+ " (" + std::to_string(jobs) + " parallel job(s), "
					+ (cpuPct < 100 ? "below-normal priority" : "normal priority") + ").", 0);
			});
		}

		int cumulativeTarget = 0;
		for (size_t idx = 0; idx < libIds.size(); ++idx) {
			if (cancelRequested_.load()) break;
			cumulativeTarget += itemWeights[idx];
			const std::string& id = libIds[idx];
			const auto* lib = catalog_.library(id);
			if (!lib) {
				batchDoneUnits_ = cumulativeTarget;
				++batchDoneItems_;
				continue;
			}
			{
				std::lock_guard<std::mutex> lk(batchStageMu_);
				batchStageLabel_ = (doDownload && doBuild ? "Updating " : (doBuild ? "Building " : "Downloading ")) + id;
			}
			CallAfter([this]() { updateBatchProgressUi(); });

			const LibRowState cur = inspectLibrary(*lib);

			if (doDownload) {
				if (cur.downloaded && !force) {
					CallAfter([this, id]() { appendLogLine("[SKIP] " + id + " already downloaded.", 3); });
				}
				else {
#ifdef _WIN32
					const fs::path bat = fs::path(creatorRoot) / "tools" / ("download_" + id + ".bat");
					if (fs::is_regular_file(bat, ec)) {
						const std::string cmd = "cmd /c \"set LIBS_ROOT=" + rootDir + "&& set PREBUILDS_ROOT=" + preRoot + "&& call \"" + bat.string() + "\" \"" + rootDir + "\" -y" + tcArg + "\"";
						CallAfter([this, cmd]() { appendLogLine("> " + cmd, 1); });
						runCommandStreaming(cmd, (fs::path(creatorRoot) / "tools").string());
					}
					else
#else
					const fs::path sh = fs::path(creatorRoot) / "tools" / ("download_" + id + ".sh");
					if (fs::is_regular_file(sh, ec)) {
						const std::string cmd = "LIBS_ROOT=\"" + rootDir + "\" PREBUILDS_ROOT=\"" + preRoot + "\" bash \"" + sh.string() + "\" \"" + rootDir + "\" -y";
						CallAfter([this, cmd]() { appendLogLine("> " + cmd, 1); });
						runCommandStreaming(cmd, (fs::path(creatorRoot) / "tools").string());
					}
					else
#endif
					if (!lib->url.empty()) {
						fs::create_directories(preRoot, ec);
						const fs::path dest = fs::path(preRoot) / id;
						std::string cmd = fs::is_directory(dest / ".git", ec)
							? ("git -C \"" + dest.string() + "\" pull --ff-only")
							: ("git clone --depth 1 \"" + lib->url + "\" \"" + dest.string() + "\"");
						CallAfter([this, cmd]() { appendLogLine("> " + cmd, 1); });
						runCommandStreaming(cmd, rootDir);
					}
					else {
						CallAfter([this, id]() { appendLogLine("[WARN] No download script or Git URL for " + id, 3); });
					}
				}
			}

			if (doBuild && !cancelRequested_.load()) {
				const bool isPartial = (cur.status.find("partial") != std::string::npos)
					|| (cur.status.find("no x86") != std::string::npos)
					|| (cur.status.find("no x64") != std::string::npos)
					|| (id == "ceres" && hasMixedCeresAbseil(outRoot));
				if (cur.built && !isPartial && !force) {
					CallAfter([this, id]() { appendLogLine("[SKIP] " + id + " already built (all expected targets present).", 3); });
				}
				else {
#ifdef _WIN32
					const fs::path bat = fs::path(creatorRoot) / "tools" / ("build_" + id + ".bat");
					if (fs::is_regular_file(bat, ec)) {
						const std::string forceFlag = force ? " --force" : "";
						const std::string jobsStr = std::to_string(jobs);
						const std::string cmd = "cmd /c \"set LIBS_ROOT=" + rootDir + "&& set PREBUILDS_ROOT=" + preRoot
							+ "&& set WXAC_BUILD_JOBS=" + jobsStr + "&& set CMAKE_BUILD_PARALLEL_LEVEL=" + jobsStr
							+ "&& call \"" + bat.string() + "\" \"" + rootDir + "\" -y" + forceFlag + tcArg + "\"";
						CallAfter([this, cmd]() { appendLogLine("> " + cmd, 1); });
						runCommandStreaming(cmd, (fs::path(creatorRoot) / "tools").string());
					}
					else {
						const fs::path src = fs::path(preRoot) / id;
						const fs::path outDir = fs::path(outRoot) / (lib->folder.empty() ? id : lib->folder);
						if (lib->buildType == "header-only") {
							const fs::path incSrc = fs::is_directory(src / "include", ec) ? (src / "include") : src;
							fs::create_directories(outDir / "include", ec);
							fs::copy(incSrc, outDir / "include", fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
							CallAfter([this, id, ec]() {
								appendLogLine(ec ? ("[ERROR] Header copy failed for " + id + ": " + ec.message())
									: ("[OK] Installed header-only " + id), ec ? 4 : 2);
							});
						}
						else if (!tcArg.empty()) {
							CallAfter([this, id]() {
								appendLogLine("[WARN] No build script for " + id + "; the generic CMake fallback builds with MSVC only.", 3);
							});
						}
						else if (fs::is_regular_file(src / "CMakeLists.txt", ec)) {
							const fs::path bdir = src / "_build_x64";
							const std::string cfgCmd = "cmake -S \"" + src.string() + "\" -B \"" + bdir.string()
								+ "\" -A x64 " + lib->cmakeArgs + " -DCMAKE_INSTALL_PREFIX=\"" + outDir.string() + "\"";
							CallAfter([this, cfgCmd]() { appendLogLine("> " + cfgCmd, 1); });
							if (runCommandStreaming(cfgCmd, src.string()) == 0) {
								const std::string bldCmd = "cmake --build \"" + bdir.string() + "\" --config Release --parallel " + std::to_string(jobs) + " --target INSTALL";
								CallAfter([this, bldCmd]() { appendLogLine("> " + bldCmd, 1); });
								runCommandStreaming(bldCmd, src.string());
							}
						}
						else {
							CallAfter([this, id]() { appendLogLine("[WARN] No build script or CMakeLists.txt for " + id, 3); });
						}
					}
#else
					const fs::path sh = fs::path(creatorRoot) / "tools" / ("build_" + id + ".sh");
					const fs::path src = fs::path(preRoot) / id;
					const fs::path outDir = fs::path(outRoot) / (lib->folder.empty() ? id : lib->folder);
					if (fs::is_regular_file(sh, ec)) {
						const std::string jobsStr = std::to_string(jobs);
						const std::string cmd = "LIBS_ROOT=\"" + rootDir + "\" PREBUILDS_ROOT=\"" + preRoot
							+ "\" WXAC_BUILD_JOBS=" + jobsStr + " CMAKE_BUILD_PARALLEL_LEVEL=" + jobsStr
							+ " bash \"" + sh.string() + "\" \"" + outDir.string() + "\" \"" + toolchain_ + "\" " + jobsStr;
						CallAfter([this, cmd]() { appendLogLine("> " + cmd, 1); });
						runCommandStreaming(cmd, (fs::path(creatorRoot) / "tools").string());
					}
					else if (lib->buildType == "header-only") {
						const fs::path incSrc = fs::is_directory(src / "include", ec) ? (src / "include") : src;
						fs::create_directories(outDir / "include", ec);
						fs::copy(incSrc, outDir / "include", fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
						CallAfter([this, id, ec]() {
							appendLogLine(ec ? ("[ERROR] Header copy failed for " + id + ": " + ec.message())
								: ("[OK] Installed header-only " + id), ec ? 4 : 2);
						});
					}
					else {
						const fs::path genericSh = fs::path(creatorRoot) / "tools" / "build_lib_linux.sh";
						if (fs::is_regular_file(genericSh, ec) && fs::is_directory(src, ec)) {
							const std::string cmd = "bash \"" + genericSh.string() + "\" \"" + src.string()
								+ "\" \"" + outDir.string() + "\" \"" + toolchain_ + "\" " + std::to_string(jobs)
								+ (lib->cmakeArgs.empty() ? std::string() : (" " + lib->cmakeArgs));
							CallAfter([this, cmd]() { appendLogLine("> " + cmd, 1); });
							runCommandStreaming(cmd, src.string());
						}
						else {
							CallAfter([this, id]() { appendLogLine("[WARN] Source folder or build_lib_linux.sh missing for " + id, 3); });
						}
					}
#endif
				}
			}

			if (batchDoneUnits_.load() < cumulativeTarget) {
				batchDoneUnits_ = cumulativeTarget;
			}
			++batchDoneItems_;
			CallAfter([this]() { updateBatchProgressUi(); });
		}

		const bool aborted = cancelRequested_.load();
		CallAfter([this, aborted]() {
			batchProgressTimer_.Stop();
			if (!aborted) {
				batchDoneUnits_ = batchTotalUnits_.load();
				batchDoneItems_ = batchTotalItems_.load();
			}
			{
				std::lock_guard<std::mutex> lk(batchStageMu_);
				batchStageLabel_ = aborted ? "Aborted" : "Finished";
			}
			updateBatchProgressUi();
			scanAll();
			appendLogLine(aborted ? "[WARN] Batch operation aborted by user." : "[OK] Batch operation finished.", aborted ? 3 : 2);
			setBusy(false);
		});
	});
}

void DependencyDoctorPanel::updateBatchProgressUi() {
	if (!batchProgressBar_ || !batchProgressLbl_) return;
	const int totU = (std::max)(1, batchTotalUnits_.load());
	const int doneU = (std::min)(totU, batchDoneUnits_.load());
	const int totI = batchTotalItems_.load();
	const int doneI = (std::min)(totI, batchDoneItems_.load());
	const int pct = (doneU * 1000) / totU;
	batchProgressBar_->SetValue(pct);

	const auto elapsedSec = std::chrono::duration_cast<std::chrono::seconds>(
		std::chrono::steady_clock::now() - batchStartTime_).count();
	auto fmtTime = [](long long sec) -> wxString {
		const long long h = sec / 3600;
		const long long m = (sec % 3600) / 60;
		const long long s = sec % 60;
		if (h > 0) return wxString::Format("%lld:%02lld:%02lld", h, m, s);
		return wxString::Format("%02lld:%02lld", m, s);
	};

	std::string stage;
	{
		std::lock_guard<std::mutex> lk(batchStageMu_);
		stage = batchStageLabel_;
	}

	wxString etaStr = "--:--";
	if (doneU > 0 && doneU < totU && elapsedSec > 0) {
		const long long etaSec = (elapsedSec * (totU - doneU)) / doneU;
		etaStr = "~" + fmtTime(etaSec);
	} else if (doneU >= totU && totI > 0) {
		etaStr = "00:00";
	}

	batchProgressLbl_->SetLabel(wxString::Format(
		"%s [%d/%d] %d%% | Elapsed: %s | ETA: %s",
		wxString::FromUTF8(stage), doneI, totI, (doneU * 100) / totU, fmtTime(elapsedSec), etaStr));
}

void DependencyDoctorPanel::applyAffinityToActiveJob() {
#ifdef _WIN32
	std::lock_guard<std::mutex> lk(activeProcMtx_);
	if (!activeJob_) return;
	HANDLE hJob = static_cast<HANDLE>(activeJob_);
	JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli{};
	jeli.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
	const uint64_t mask = buildAffinityMask_.load();
	if (mask != 0) {
		DWORD_PTR procMask = 0, sysMask = 0;
		GetProcessAffinityMask(GetCurrentProcess(), &procMask, &sysMask);
		const DWORD_PTR masked = static_cast<DWORD_PTR>(mask) & (sysMask != 0 ? sysMask : static_cast<DWORD_PTR>(mask));
		if (masked != 0) {
			jeli.BasicLimitInformation.LimitFlags |= JOB_OBJECT_LIMIT_AFFINITY;
			jeli.BasicLimitInformation.Affinity = masked;
		}
	}
	SetInformationJobObject(hJob, JobObjectExtendedLimitInformation, &jeli, sizeof(jeli));
#endif
}

void DependencyDoctorPanel::openUsageMetricsWindow() {
	if (subNotebook_ && subNotebook_->GetPageCount() >= 3) {
		subNotebook_->SetSelection(2);
	}
}

void DependencyDoctorPanel::reattachMetrics() {
	if (!metricsHost_ || !metricsContent_) return;
	if (metricsContent_->GetParent() != metricsHost_) {
		if (auto* curSizer = metricsContent_->GetContainingSizer()) {
			curSizer->Detach(metricsContent_);
		}
		metricsContent_->Reparent(metricsHost_);
		metricsHost_->GetSizer()->Insert(0, metricsContent_, 1, wxEXPAND);
	}
	metricsContent_->Show();
	if (metricsPlaceholder_) metricsPlaceholder_->Hide();
	if (metricsDetachBtn_) metricsDetachBtn_->Show();
	if (metricsFloatFrame_) {
		auto* f = metricsFloatFrame_;
		metricsFloatFrame_ = nullptr;
		f->Destroy();
	}
	metricsHost_->Layout();
}

wxWindow* DependencyDoctorPanel::createUsageMetricsTab(wxWindow* parent) {
	const int logical = static_cast<int>((std::max)(1u, std::thread::hardware_concurrency()));
	const int shownThreads = (std::min)(64, logical);
	if (buildAffinityMask_.load() == 0) {
		uint64_t allMask = (shownThreads >= 64) ? ~uint64_t(0) : ((uint64_t(1) << shownThreads) - 1);
		buildAffinityMask_ = allMask;
	}

	metricsHost_ = new wxPanel(parent);
	auto* hostSizer = new wxBoxSizer(wxVERTICAL);

	metricsContent_ = new wxScrolledWindow(metricsHost_, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxHSCROLL | wxVSCROLL);
	metricsContent_->SetScrollRate(12, 12);
	auto* page = metricsContent_;
	auto* sizer = new wxBoxSizer(wxVERTICAL);

	metricsPlaceholder_ = new wxPanel(metricsHost_);
	{
		auto* phSizer = new wxBoxSizer(wxVERTICAL);
		phSizer->AddStretchSpacer(1);
		auto* phLbl = new wxStaticText(metricsPlaceholder_, wxID_ANY,
			"Usage Metrics is detached in a floating window.");
		phLbl->SetFont(phLbl->GetFont().Bold());
		auto* anchorBtn = new wxButton(metricsPlaceholder_, wxID_ANY, "Anchor Back");
		anchorBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { reattachMetrics(); });
		phSizer->Add(phLbl, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 10);
		phSizer->Add(anchorBtn, 0, wxALIGN_CENTER_HORIZONTAL);
		phSizer->AddStretchSpacer(1);
		metricsPlaceholder_->SetSizer(phSizer);
		metricsPlaceholder_->Hide();
	}

	class ColorUsageBar final : public wxPanel {
	public:
		ColorUsageBar(wxWindow* p, wxSize sz, bool showText)
			: wxPanel(p, wxID_ANY, wxDefaultPosition, sz, wxBORDER_NONE), showText_(showText) {
			SetBackgroundStyle(wxBG_STYLE_PAINT);
			Bind(wxEVT_PAINT, &ColorUsageBar::onPaint, this);
		}
		void SetValue(int pct) {
			const int clamped = (std::max)(0, (std::min)(100, pct));
			if (clamped != pct_) {
				pct_ = clamped;
				Refresh(false);
			}
		}
	private:
		void onPaint(wxPaintEvent&) {
			wxAutoBufferedPaintDC dc(this);
			const wxSize sz = GetClientSize();
			const wxColour trackBg(38, 42, 48);
			const wxColour borderCol(75, 82, 92);
			dc.SetBrush(wxBrush(trackBg));
			dc.SetPen(wxPen(borderCol));
			dc.DrawRectangle(0, 0, sz.GetWidth(), sz.GetHeight());

			wxColour fillCol(46, 160, 67); // 0..55% green
			if (pct_ > 80) {
				fillCol = wxColour(215, 58, 73); // >80% red
			} else if (pct_ > 55) {
				fillCol = wxColour(235, 130, 30); // 56..80% orange
			}

			const int innerW = (std::max)(0, sz.GetWidth() - 2);
			const int innerH = (std::max)(0, sz.GetHeight() - 2);
			const int fillW = (innerW * pct_) / 100;
			if (fillW > 0 && innerH > 0) {
				dc.SetBrush(wxBrush(fillCol));
				dc.SetPen(*wxTRANSPARENT_PEN);
				dc.DrawRectangle(1, 1, fillW, innerH);
			}
			if (showText_) {
				dc.SetTextForeground(*wxWHITE);
				dc.SetFont(GetFont().Bold());
				const wxString txt = wxString::Format("%d%%", pct_);
				const wxSize tsz = dc.GetTextExtent(txt);
				dc.DrawText(txt, (sz.GetWidth() - tsz.GetWidth()) / 2, (sz.GetHeight() - tsz.GetHeight()) / 2);
			}
		}
		int pct_ = 0;
		bool showText_ = false;
	};

	struct CpuDetailsInfo {
		std::string brand = "Unknown CPU";
		std::string vendor = "Unknown";
		std::string arch = "x64";
		int baseMhz = 0;
		int physicalCores = 1;
		int logicalThreads = 1;
		int l1Kb = 0;
		int l2Kb = 0;
		int l3Kb = 0;
		int tjMaxC = 100;
		int defaultThresholdC = 80;
	};

	auto queryCpuDetails = [logical]() -> CpuDetailsInfo {
		CpuDetailsInfo info;
		info.logicalThreads = logical;
#ifdef _WIN32
		SYSTEM_INFO si{};
		GetNativeSystemInfo(&si);
		switch (si.wProcessorArchitecture) {
			case PROCESSOR_ARCHITECTURE_AMD64: info.arch = "x64 (AMD64)"; break;
			case PROCESSOR_ARCHITECTURE_INTEL: info.arch = "x86"; break;
			case PROCESSOR_ARCHITECTURE_ARM64: info.arch = "ARM64"; break;
			default: info.arch = "Unknown"; break;
		}
		HKEY hKey = nullptr;
		if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
			L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
			wchar_t buf[256]{};
			DWORD sz = sizeof(buf);
			DWORD type = 0;
			if (RegQueryValueExW(hKey, L"ProcessorNameString", nullptr, &type, reinterpret_cast<LPBYTE>(buf), &sz) == ERROR_SUCCESS) {
				info.brand = trimAscii(wxString(buf).ToStdString());
			}
			sz = sizeof(buf);
			if (RegQueryValueExW(hKey, L"VendorIdentifier", nullptr, &type, reinterpret_cast<LPBYTE>(buf), &sz) == ERROR_SUCCESS) {
				info.vendor = trimAscii(wxString(buf).ToStdString());
			}
			DWORD mhz = 0;
			sz = sizeof(mhz);
			if (RegQueryValueExW(hKey, L"~MHz", nullptr, &type, reinterpret_cast<LPBYTE>(&mhz), &sz) == ERROR_SUCCESS) {
				info.baseMhz = static_cast<int>(mhz);
			}
			RegCloseKey(hKey);
		}
		DWORD len = 0;
		GetLogicalProcessorInformationEx(RelationAll, nullptr, &len);
		if (len > 0) {
			std::vector<uint8_t> raw(len);
			if (GetLogicalProcessorInformationEx(RelationAll,
				reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(raw.data()), &len)) {
				int cores = 0;
				DWORD off = 0;
				while (off < len) {
					auto* rec = reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(raw.data() + off);
					if (rec->Relationship == RelationProcessorCore) {
						++cores;
					} else if (rec->Relationship == RelationCache) {
						const int kb = static_cast<int>(rec->Cache.CacheSize / 1024);
						if (rec->Cache.Level == 1) info.l1Kb += kb;
						else if (rec->Cache.Level == 2) info.l2Kb += kb;
						else if (rec->Cache.Level == 3) info.l3Kb += kb;
					}
					off += rec->Size;
				}
				if (cores > 0) info.physicalCores = cores;
			}
		}
		const std::string lowBrand = toLowerAscii(info.brand);
		if (lowBrand.find("amd") != std::string::npos || lowBrand.find("ryzen") != std::string::npos) {
			info.tjMaxC = 95;
		} else {
			info.tjMaxC = 100;
		}
		info.defaultThresholdC = static_cast<int>(std::round(info.tjMaxC * 0.80));
#else
		info.physicalCores = (std::max)(1, logical / 2);
		info.defaultThresholdC = 80;
#endif
		return info;
	};

	struct TempProbe {
		int cachedSource = -1; // 0=LHM, 1=OHM, 2=ThermalZoneInfo, 3=MSAcpi, 4=HWiNFO, 5=CoreTemp, 6=PDH, 7=TempProbe
		std::string sourceLabel = "N/A";
		int detectedTjMax = 0;
		std::string lastDiag;

		double readCelsius() {
#ifdef _WIN32
			std::ostringstream diag;
			const HRESULT coHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
			const bool needUninit = (coHr == S_OK);
			IWbemLocator* pLoc = nullptr;
			if (FAILED(CoCreateInstance(CLSID_WbemLocator, nullptr, CLSCTX_INPROC_SERVER,
				IID_IWbemLocator, reinterpret_cast<void**>(&pLoc))) || !pLoc) {
				if (needUninit) CoUninitialize();
				lastDiag = "CoCreateInstance(WbemLocator) failed";
				return -1.0;
			}

			auto queryNs = [&](const wchar_t* ns, const wchar_t* wql, const char* tag,
				auto&& extractFn) -> double {
				IWbemServices* pSvc = nullptr;
				BSTR bNs = SysAllocString(ns);
				HRESULT hr = pLoc->ConnectServer(bNs, nullptr, nullptr, nullptr, 0, nullptr, nullptr, &pSvc);
				SysFreeString(bNs);
				if (FAILED(hr) || !pSvc) {
					diag << tag << ":conn=0x" << std::hex << static_cast<unsigned long>(hr) << std::dec << " ";
					return -1.0;
				}
				CoSetProxyBlanket(pSvc, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr,
					RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE);
				IEnumWbemClassObject* pEnum = nullptr;
				BSTR bLang = SysAllocString(L"WQL");
				BSTR bQuery = SysAllocString(wql);
				hr = pSvc->ExecQuery(bLang, bQuery,
					WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, nullptr, &pEnum);
				SysFreeString(bLang);
				SysFreeString(bQuery);
				double result = -1.0;
				if (SUCCEEDED(hr) && pEnum) {
					result = extractFn(pEnum);
					if (result <= 0.0) diag << tag << ":no_valid_val ";
					pEnum->Release();
				} else {
					diag << tag << ":qry=0x" << std::hex << static_cast<unsigned long>(hr) << std::dec << " ";
				}
				pSvc->Release();
				return result;
			};

			auto readVariantDouble = [](IWbemClassObject* obj, const wchar_t* prop, double& outVal) -> bool {
				VARIANT vt;
				VariantInit(&vt);
				if (SUCCEEDED(obj->Get(prop, 0, &vt, nullptr, nullptr))) {
					if (vt.vt != VT_NULL && vt.vt != VT_EMPTY) {
						VARIANT vtNum;
						VariantInit(&vtNum);
						if (SUCCEEDED(VariantChangeType(&vtNum, &vt, 0, VT_R8))) {
							outVal = vtNum.dblVal;
							VariantClear(&vtNum);
							VariantClear(&vt);
							return true;
						}
						VariantClear(&vtNum);
					}
				}
				VariantClear(&vt);
				return false;
			};

			auto tryLhmOhm = [&](const wchar_t* ns, const char* tag) -> double {
				return queryNs(ns, L"SELECT Name, Value FROM Sensor WHERE SensorType='Temperature'", tag,
					[&](IEnumWbemClassObject* pEnum) -> double {
						double bestCpu = -1.0;
						double maxAny = -1.0;
						IWbemClassObject* pObj = nullptr;
						ULONG uRet = 0;
						while (SUCCEEDED(pEnum->Next(WBEM_INFINITE, 1, &pObj, &uRet)) && uRet > 0) {
							VARIANT vtName;
							VariantInit(&vtName);
							std::string sname;
							if (SUCCEEDED(pObj->Get(L"Name", 0, &vtName, nullptr, nullptr)) && vtName.vt == VT_BSTR && vtName.bstrVal) {
								sname = toLowerAscii(wxString(vtName.bstrVal).ToStdString());
							}
							VariantClear(&vtName);
							double val = -1.0;
							if (readVariantDouble(pObj, L"Value", val) && val > 5.0 && val < 130.0) {
								if (val > maxAny) maxAny = val;
								if (sname.find("package") != std::string::npos ||
									sname.find("tctl") != std::string::npos ||
									sname.find("tdie") != std::string::npos ||
									sname.find("cpu") != std::string::npos ||
									sname.find("core") != std::string::npos) {
									if (val > bestCpu) bestCpu = val;
								}
							}
							pObj->Release();
						}
						return (bestCpu > 0.0) ? bestCpu : maxAny;
					});
			};

			auto tryThermalZoneInfo = [&]() -> double {
				return queryNs(L"ROOT\\CIMV2",
					L"SELECT HighPrecisionTemperature, Temperature FROM Win32_PerfFormattedData_Counters_ThermalZoneInformation", "TZ",
					[&](IEnumWbemClassObject* pEnum) -> double {
						double best = -1.0;
						IWbemClassObject* pObj = nullptr;
						ULONG uRet = 0;
						while (SUCCEEDED(pEnum->Next(WBEM_INFINITE, 1, &pObj, &uRet)) && uRet > 0) {
							double hp = 0.0, tp = 0.0;
							double c = -1.0;
							if (readVariantDouble(pObj, L"HighPrecisionTemperature", hp) && hp > 2732.0) {
								c = (hp / 10.0) - 273.15;
							} else if (readVariantDouble(pObj, L"Temperature", tp) && tp > 273.0) {
								c = tp - 273.15;
							}
							if (c > 5.0 && c < 130.0 && c > best) best = c;
							pObj->Release();
						}
						return best;
					});
			};

			auto tryAcpi = [&]() -> double {
				return queryNs(L"ROOT\\WMI",
					L"SELECT CurrentTemperature, CriticalTripPoint FROM MSAcpi_ThermalZoneTemperature", "ACPI",
					[&](IEnumWbemClassObject* pEnum) -> double {
						double best = -1.0;
						IWbemClassObject* pObj = nullptr;
						ULONG uRet = 0;
						while (SUCCEEDED(pEnum->Next(WBEM_INFINITE, 1, &pObj, &uRet)) && uRet > 0) {
							double cur = 0.0, crit = 0.0;
							if (readVariantDouble(pObj, L"CurrentTemperature", cur) && cur > 2732.0) {
								const double c = (cur / 10.0) - 273.15;
								if (c > 5.0 && c < 130.0 && c > best) best = c;
							}
							if (readVariantDouble(pObj, L"CriticalTripPoint", crit) && crit > 2732.0) {
								const int tc = static_cast<int>(std::round((crit / 10.0) - 273.15));
								if (tc >= 70 && tc <= 125) detectedTjMax = tc;
							}
							pObj->Release();
						}
						return best;
					});
			};

			auto tryWin32TempProbe = [&]() -> double {
				return queryNs(L"ROOT\\CIMV2",
					L"SELECT CurrentReading FROM Win32_TemperatureProbe", "W32TP",
					[&](IEnumWbemClassObject* pEnum) -> double {
						double best = -1.0;
						IWbemClassObject* pObj = nullptr;
						ULONG uRet = 0;
						while (SUCCEEDED(pEnum->Next(WBEM_INFINITE, 1, &pObj, &uRet)) && uRet > 0) {
							double cur = 0.0;
							if (readVariantDouble(pObj, L"CurrentReading", cur)) {
								double c = (cur > 200.0) ? (cur / 10.0) : cur;
								if (c > 5.0 && c < 130.0 && c > best) best = c;
							}
							pObj->Release();
						}
						return best;
					});
			};

			auto tryPdhThermal = [&]() -> double {
				PDH_HQUERY hq = nullptr;
				if (PdhOpenQueryW(nullptr, 0, &hq) != ERROR_SUCCESS) return -1.0;
				PDH_HCOUNTER hc = nullptr;
				double best = -1.0;
				if (PdhAddEnglishCounterW(hq, L"\\Thermal Zone Information(*)\\High Precision Temperature", 0, &hc) == ERROR_SUCCESS ||
					PdhAddEnglishCounterW(hq, L"\\Thermal Zone Information(*)\\Temperature", 0, &hc) == ERROR_SUCCESS) {
					if (PdhCollectQueryData(hq) == ERROR_SUCCESS) {
						DWORD bufSz = 0, itemCount = 0;
						if (PdhGetFormattedCounterArrayW(hc, PDH_FMT_DOUBLE, &bufSz, &itemCount, nullptr) == PDH_MORE_DATA && bufSz > 0) {
							std::vector<uint8_t> buf(bufSz);
							auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buf.data());
							if (PdhGetFormattedCounterArrayW(hc, PDH_FMT_DOUBLE, &bufSz, &itemCount, items) == ERROR_SUCCESS) {
								for (DWORD i = 0; i < itemCount; ++i) {
									const double v = items[i].FmtValue.doubleValue;
									double c = (v > 2732.0) ? ((v / 10.0) - 273.15) : ((v > 273.0) ? (v - 273.15) : v);
									if (c > 5.0 && c < 130.0 && c > best) best = c;
								}
							}
						}
					}
				}
				PdhCloseQuery(hq);
				if (best <= 0.0) diag << "PDH:none ";
				return best;
			};

			double temp = -1.0;

			// Also check HWiNFO64 Gadget Registry (HKCU\Software\HWiNFO64\VSB)
			auto tryHwinfoReg = [&]() -> double {
				HKEY hKey = nullptr;
				if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\HWiNFO64\\VSB", 0, KEY_READ, &hKey) != ERROR_SUCCESS) return -1.0;
				double best = -1.0;
				for (int idx = 0; idx < 128; ++idx) {
					wchar_t lName[32]{}, vName[32]{};
					swprintf(lName, 32, L"Label%d", idx);
					swprintf(vName, 32, L"ValueRaw%d", idx);
					wchar_t lBuf[128]{}, vBuf[128]{};
					DWORD lSz = sizeof(lBuf), vSz = sizeof(vBuf);
					if (RegQueryValueExW(hKey, lName, nullptr, nullptr, reinterpret_cast<LPBYTE>(lBuf), &lSz) != ERROR_SUCCESS) break;
					const std::string lbl = toLowerAscii(wxString(lBuf).ToStdString());
					if (lbl.find("tctl") != std::string::npos || lbl.find("tdie") != std::string::npos ||
						lbl.find("cpu package") != std::string::npos || lbl.find("cpu (") != std::string::npos ||
						lbl.find("core max") != std::string::npos) {
						if (RegQueryValueExW(hKey, vName, nullptr, nullptr, reinterpret_cast<LPBYTE>(vBuf), &vSz) == ERROR_SUCCESS) {
							const double val = std::atof(wxString(vBuf).ToStdString().c_str());
							if (val > 5.0 && val < 130.0 && val > best) best = val;
						}
					}
				}
				RegCloseKey(hKey);
				return best;
			};

			// Also check CoreTemp shared memory
			auto tryCoreTemp = [&]() -> double {
				HANDLE hMap = OpenFileMappingW(FILE_MAP_READ, FALSE, L"CoreTempMappingObject");
				if (!hMap) return -1.0;
				struct CoreTempShm {
					unsigned int uiLoad[256];
					unsigned int uiTjMax[128];
					unsigned int uiCoreCnt;
					unsigned int uiCPUCnt;
					float fTemp[256];
					float fVID;
					float fCPUSpeed;
					float fFSBSpeed;
					float fMultiplier;
					char sCPUName[100];
					unsigned char ucFahrenheit;
					unsigned char ucDeltaToTjMax;
				};
				double best = -1.0;
				if (const auto* p = static_cast<const CoreTempShm*>(MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, sizeof(CoreTempShm)))) {
					const unsigned int cores = (std::min)(256u, p->uiCoreCnt > 0 ? p->uiCoreCnt : 1u);
					for (unsigned int i = 0; i < cores; ++i) {
						double c = p->fTemp[i];
						if (p->ucDeltaToTjMax && p->uiTjMax[0] > 0) c = static_cast<double>(p->uiTjMax[0]) - c;
						if (p->ucFahrenheit) c = (c - 32.0) * 5.0 / 9.0;
						if (c > 5.0 && c < 130.0 && c > best) best = c;
					}
					if (p->uiTjMax[0] >= 70 && p->uiTjMax[0] <= 125) detectedTjMax = static_cast<int>(p->uiTjMax[0]);
					UnmapViewOfFile(p);
				}
				CloseHandle(hMap);
				return best;
			};

			if (cachedSource == 4) { temp = tryHwinfoReg(); if (temp > 0.0) { pLoc->Release(); if (needUninit) CoUninitialize(); return temp; } }
			if (cachedSource == 5) { temp = tryCoreTemp(); if (temp > 0.0) { pLoc->Release(); if (needUninit) CoUninitialize(); return temp; } }

			static bool secInit = false;
			if (!secInit) {
				CoInitializeSecurity(nullptr, -1, nullptr, nullptr, RPC_C_AUTHN_LEVEL_DEFAULT,
					RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE, nullptr);
				secInit = true;
			}

			for (int k = 0; k < 6; ++k) {
				const int src = (cachedSource >= 0 && cachedSource < 6 && k == 0) ? cachedSource : k;
				if (cachedSource >= 0 && cachedSource < 6 && k > 0 && src == cachedSource) continue;
				if (src == 0) { temp = tryLhmOhm(L"ROOT\\LibreHardwareMonitor", "LHM"); if (temp > 0.0) { cachedSource = 0; sourceLabel = "LibreHardwareMonitor"; break; } }
				if (src == 1) { temp = tryLhmOhm(L"ROOT\\OpenHardwareMonitor", "OHM"); if (temp > 0.0) { cachedSource = 1; sourceLabel = "OpenHardwareMonitor"; break; } }
				if (src == 2) { temp = tryThermalZoneInfo(); if (temp > 0.0) { cachedSource = 2; sourceLabel = "Win32 ThermalZone"; break; } }
				if (src == 3) { temp = tryAcpi(); if (temp > 0.0) { cachedSource = 3; sourceLabel = "ACPI ThermalZone"; break; } }
				if (src == 4) { temp = tryPdhThermal(); if (temp > 0.0) { cachedSource = 6; sourceLabel = "PDH ThermalZone"; break; } }
				if (src == 5) { temp = tryWin32TempProbe(); if (temp > 0.0) { cachedSource = 7; sourceLabel = "Win32 TempProbe"; break; } }
			}
			if (temp <= 0.0) { temp = tryHwinfoReg(); if (temp > 0.0) { cachedSource = 4; sourceLabel = "HWiNFO64"; } }
			if (temp <= 0.0) { temp = tryCoreTemp(); if (temp > 0.0) { cachedSource = 5; sourceLabel = "CoreTemp"; } }
			lastDiag = diag.str();
			pLoc->Release();
			if (needUninit) CoUninitialize();
			return temp;
#else
			return -1.0;
#endif
		}
	};

	auto cpuDetails = std::make_shared<CpuDetailsInfo>(queryCpuDetails());
	auto tempProbe = std::make_shared<TempProbe>();
	const double initTemp = tempProbe->readCelsius();
	if (initTemp < 0.0 && !tempProbe->lastDiag.empty()) {
		const std::string diagCopy = tempProbe->lastDiag;
		CallAfter([this, diagCopy]() {
			appendLogLine("[INFO] CPU Temp probes unavailable (" + diagCopy + ") - AMD Adrenalin uses its own AMDRyzenMasterDriver; open LibreHardwareMonitor/CoreTemp/HWiNFO for live sensor.", 0);
		});
	}
	if (tempProbe->detectedTjMax > 0) {
		cpuDetails->tjMaxC = tempProbe->detectedTjMax;
		cpuDetails->defaultThresholdC = static_cast<int>(std::round(cpuDetails->tjMaxC * 0.80));
	}

	auto* brandRow = new wxBoxSizer(wxHORIZONTAL);
	auto* brandLbl = new wxStaticText(page, wxID_ANY, wxString::Format(
		"CPU: %s  |  Vendor: %s  |  Arch: %s",
		wxString::FromUTF8(cpuDetails->brand),
		wxString::FromUTF8(cpuDetails->vendor),
		wxString::FromUTF8(cpuDetails->arch)));
	brandLbl->SetFont(brandLbl->GetFont().Bold());
	metricsDetachBtn_ = new wxButton(page, wxID_ANY, "Detach Window");
	brandRow->Add(brandLbl, 1, wxALIGN_CENTER_VERTICAL);
	brandRow->Add(metricsDetachBtn_, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 8);

	auto* specLbl = new wxStaticText(page, wxID_ANY, wxString::Format(
		"Base Clock: %d MHz  |  Cores/Threads: %dC / %dT  |  Cache L1/L2/L3: %d KB / %d KB / %d MB  |  Max Limit (TjMax): %d C",
		cpuDetails->baseMhz, cpuDetails->physicalCores, cpuDetails->logicalThreads,
		cpuDetails->l1Kb, cpuDetails->l2Kb, cpuDetails->l3Kb / 1024, cpuDetails->tjMaxC));

	auto* usageRow = new wxBoxSizer(wxHORIZONTAL);
	auto* usageLbl = new wxStaticText(page, wxID_ANY, "Real-Time System CPU Usage: --%");
	usageLbl->SetFont(usageLbl->GetFont().Bold());
	auto* tempLbl = new wxStaticText(page, wxID_ANY, "CPU Temp: -- C");
	tempLbl->SetFont(tempLbl->GetFont().Bold());
	usageRow->Add(usageLbl, 1, wxALIGN_CENTER_VERTICAL);
	usageRow->Add(tempLbl, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 12);

	auto* cpuBar = new ColorUsageBar(page, wxSize(-1, 20), true);
	auto* jobsLbl = new wxStaticText(page, wxID_ANY, "Build Allocation: --");
	auto* headroomLbl = new wxStaticText(page, wxID_ANY, "Safe Headroom: --");
	auto* taskLbl = new wxStaticText(page, wxID_ANY, "Active Task: Idle");

	sizer->Add(brandRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 8);
	sizer->Add(specLbl, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP | wxBOTTOM, 4);
	sizer->Add(usageRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 4);
	sizer->Add(cpuBar, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
	sizer->Add(jobsLbl, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 3);
	sizer->Add(headroomLbl, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 3);
	sizer->Add(taskLbl, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

	auto* thermalRow = new wxBoxSizer(wxHORIZONTAL);
	auto* thermalChk = new wxCheckBox(page, wxID_ANY, "Auto-Throttle by Temp");
	thermalChk->SetValue(true);
	thermalRow->Add(thermalChk, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
	thermalRow->Add(new wxStaticText(page, wxID_ANY, "Keep Temp Under (C):"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
	auto* thermalSpin = new wxSpinCtrl(page, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(64, -1),
		wxSP_ARROW_KEYS, 40, 115, cpuDetails->defaultThresholdC);
	thermalRow->Add(thermalSpin, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
	auto* thermalStatusLbl = new wxStaticText(page, wxID_ANY, wxString::Format(
		"Default: %d C (-20%% margin below %d C) | Status: Ready",
		cpuDetails->defaultThresholdC, cpuDetails->tjMaxC));
	thermalRow->Add(thermalStatusLbl, 1, wxALIGN_CENTER_VERTICAL);
	sizer->Add(thermalRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

	auto* ctrlRow = new wxGridSizer(1, 4, 0, 6);
	auto* res1Btn = new wxButton(page, wxID_ANY, "Reserve 1 Core Free");
	auto* res2Btn = new wxButton(page, wxID_ANY, "Reserve 2 Cores Free");
	auto* allBtn = new wxButton(page, wxID_ANY, "Enable All Threads");
	auto* applyBtn = new wxButton(page, wxID_ANY, "Apply to Running Build");
	ctrlRow->Add(res1Btn, 1, wxEXPAND);
	ctrlRow->Add(res2Btn, 1, wxEXPAND);
	ctrlRow->Add(allBtn, 1, wxEXPAND);
	ctrlRow->Add(applyBtn, 1, wxEXPAND);
	sizer->Add(ctrlRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

	auto* thrScroll = new wxScrolledWindow(page, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL | wxBORDER_SUNKEN);
	thrScroll->SetMinSize(wxSize(-1, 140));
	thrScroll->SetScrollRate(0, 12);
	auto* thrGrid = new wxFlexGridSizer(2, 6, 10);
	thrGrid->AddGrowableCol(0, 1);
	thrGrid->AddGrowableCol(1, 1);

	struct ThreadRowUi {
		wxCheckBox* chk = nullptr;
		ColorUsageBar* bar = nullptr;
		wxStaticText* pctLbl = nullptr;
	};
	auto threadRows = std::make_shared<std::vector<ThreadRowUi>>(static_cast<size_t>(shownThreads));
	const uint64_t initMask = buildAffinityMask_.load();
	const int digits = (shownThreads >= 100) ? 3 : ((shownThreads >= 10) ? 2 : 1);
	for (int i = 0; i < shownThreads; ++i) {
		auto* rowBox = new wxBoxSizer(wxHORIZONTAL);
		auto* chk = new wxCheckBox(thrScroll, wxID_ANY, wxString::Format("T%0*d", digits, i + 1));
		chk->SetValue((initMask & (uint64_t(1) << i)) != 0);
		auto* bar = new ColorUsageBar(thrScroll, wxSize(90, 14), false);
		auto* lbl = new wxStaticText(thrScroll, wxID_ANY, "  0%", wxDefaultPosition, wxSize(40, -1));
		rowBox->Add(chk, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
		rowBox->Add(bar, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
		rowBox->Add(lbl, 0, wxALIGN_CENTER_VERTICAL);
		thrGrid->Add(rowBox, 1, wxEXPAND);
		(*threadRows)[static_cast<size_t>(i)] = { chk, bar, lbl };
	}
	thrScroll->SetSizer(thrGrid);
	sizer->Add(thrScroll, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

	auto* noteLbl = new wxStaticText(page, wxID_ANY,
		"Bars: Green 0-55% | Orange 56-80% | Red >80%. Auto-Throttle steps down active threads (down to 1) when temp >= threshold.");
	sizer->Add(noteLbl, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
	page->SetSizer(sizer);
	page->FitInside();

	struct CpuSampler {
		uint64_t prevIdle = 0;
		uint64_t prevTotal = 0;
		bool initialized = false;
		std::vector<int64_t> prevThrIdle;
		std::vector<int64_t> prevThrTotal;
		bool thrInitialized = false;

		double samplePercent() {
#ifdef _WIN32
			FILETIME idleFt{}, kernFt{}, userFt{};
			if (!GetSystemTimes(&idleFt, &kernFt, &userFt)) return -1.0;
			auto toU64 = [](const FILETIME& ft) -> uint64_t {
				return (static_cast<uint64_t>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
			};
			const uint64_t idle = toU64(idleFt);
			const uint64_t total = toU64(kernFt) + toU64(userFt);
			if (!initialized) {
				prevIdle = idle;
				prevTotal = total;
				initialized = true;
				return 0.0;
			}
			const uint64_t dIdle = idle - prevIdle;
			const uint64_t dTotal = total - prevTotal;
			prevIdle = idle;
			prevTotal = total;
			if (dTotal == 0) return 0.0;
			const double pct = 100.0 * (1.0 - static_cast<double>(dIdle) / static_cast<double>(dTotal));
			return (std::max)(0.0, (std::min)(100.0, pct));
#else
			return -1.0;
#endif
		}

		std::vector<double> samplePerThread(int count) {
			std::vector<double> out(static_cast<size_t>(count), -1.0);
#ifdef _WIN32
			struct SysProcPerfInfo {
				LARGE_INTEGER IdleTime;
				LARGE_INTEGER KernelTime;
				LARGE_INTEGER UserTime;
				LARGE_INTEGER DpcTime;
				LARGE_INTEGER InterruptTime;
				ULONG InterruptCount;
			};
			using NtQuerySysInfoFn = LONG(WINAPI*)(ULONG, PVOID, ULONG, PULONG);
			static auto fn = reinterpret_cast<NtQuerySysInfoFn>(
				GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQuerySystemInformation"));
			if (!fn) return out;
			std::vector<SysProcPerfInfo> info(static_cast<size_t>(count));
			ULONG retLen = 0;
			if (fn(8 /*SystemProcessorPerformanceInformation*/, info.data(),
				static_cast<ULONG>(info.size() * sizeof(SysProcPerfInfo)), &retLen) != 0) {
				return out;
			}
			if (!thrInitialized || prevThrIdle.size() != static_cast<size_t>(count)) {
				prevThrIdle.resize(static_cast<size_t>(count));
				prevThrTotal.resize(static_cast<size_t>(count));
				for (int i = 0; i < count; ++i) {
					prevThrIdle[static_cast<size_t>(i)] = info[static_cast<size_t>(i)].IdleTime.QuadPart;
					prevThrTotal[static_cast<size_t>(i)] = info[static_cast<size_t>(i)].KernelTime.QuadPart + info[static_cast<size_t>(i)].UserTime.QuadPart;
					out[static_cast<size_t>(i)] = 0.0;
				}
				thrInitialized = true;
				return out;
			}
			for (int i = 0; i < count; ++i) {
				const size_t idx = static_cast<size_t>(i);
				const int64_t idle = info[idx].IdleTime.QuadPart;
				const int64_t total = info[idx].KernelTime.QuadPart + info[idx].UserTime.QuadPart;
				const int64_t dIdle = idle - prevThrIdle[idx];
				const int64_t dTotal = total - prevThrTotal[idx];
				prevThrIdle[idx] = idle;
				prevThrTotal[idx] = total;
				if (dTotal > 0) {
					const double pct = 100.0 * (1.0 - static_cast<double>(dIdle) / static_cast<double>(dTotal));
					out[idx] = (std::max)(0.0, (std::min)(100.0, pct));
				} else {
					out[idx] = 0.0;
				}
			}
#endif
			return out;
		}
	};

	auto sampler = std::make_shared<CpuSampler>();
	sampler->samplePercent();
	sampler->samplePerThread(shownThreads);

	auto userTargetMask = std::make_shared<uint64_t>(buildAffinityMask_.load());
	auto lastTemp = std::make_shared<double>(initTemp);
	auto tickCounter = std::make_shared<int>(0);

	auto applyMaskToCheckboxes = [threadRows, shownThreads](uint64_t m) {
		for (int i = 0; i < shownThreads; ++i) {
			(*threadRows)[static_cast<size_t>(i)].chk->SetValue((m & (uint64_t(1) << i)) != 0);
		}
	};

	auto syncMaskFromUi = [this, threadRows, shownThreads, userTargetMask](bool updateTarget) {
		uint64_t m = 0;
		for (int i = 0; i < shownThreads; ++i) {
			if ((*threadRows)[static_cast<size_t>(i)].chk->GetValue()) {
				m |= (uint64_t(1) << i);
			}
		}
		if (m == 0) {
			m = 1;
			(*threadRows)[0].chk->SetValue(true);
		}
		if (updateTarget) *userTargetMask = m;
		buildAffinityMask_ = m;
		applyAffinityToActiveJob();
	};

	for (int i = 0; i < shownThreads; ++i) {
		(*threadRows)[static_cast<size_t>(i)].chk->Bind(wxEVT_CHECKBOX, [syncMaskFromUi](wxCommandEvent&) {
			syncMaskFromUi(true);
		});
	}

	auto reserveCores = [threadRows, shownThreads, cpuDetails, syncMaskFromUi](int freeCores) {
		const int phys = (std::max)(1, cpuDetails->physicalCores);
		const int threadsPerCore = (std::max)(1, shownThreads / phys);
		const int freeThreads = freeCores * threadsPerCore;
		const int keep = (std::max)(1, shownThreads - freeThreads);
		for (int i = 0; i < shownThreads; ++i) {
			(*threadRows)[static_cast<size_t>(i)].chk->SetValue(i < keep);
		}
		syncMaskFromUi(true);
	};

	res1Btn->Bind(wxEVT_BUTTON, [reserveCores](wxCommandEvent&) { reserveCores(1); });
	res2Btn->Bind(wxEVT_BUTTON, [reserveCores](wxCommandEvent&) { reserveCores(2); });
	allBtn->Bind(wxEVT_BUTTON, [threadRows, shownThreads, syncMaskFromUi](wxCommandEvent&) {
		for (int i = 0; i < shownThreads; ++i) (*threadRows)[static_cast<size_t>(i)].chk->SetValue(true);
		syncMaskFromUi(true);
	});
	applyBtn->Bind(wxEVT_BUTTON, [syncMaskFromUi](wxCommandEvent&) { syncMaskFromUi(true); });

	auto refreshMetrics = [this, sampler, tempProbe, cpuDetails, usageLbl, tempLbl, cpuBar, jobsLbl, headroomLbl, taskLbl,
		thermalChk, thermalSpin, thermalStatusLbl, threadRows, shownThreads, logical, userTargetMask, lastTemp, tickCounter, applyMaskToCheckboxes]() {
		const int pctCfg = selectedCpuPercent();
		const int jobs = selectedBuildJobs();
		const double sysPct = sampler->samplePercent();
		const auto thrPcts = sampler->samplePerThread(shownThreads);

		++(*tickCounter);
		if ((*tickCounter % 4) == 0) {
			*lastTemp = tempProbe->readCelsius();
		}
		const double curTemp = *lastTemp;

		if (curTemp >= 0.0) {
			tempLbl->SetLabel(wxString::Format("CPU Temp: %.1f C (%s)", curTemp, wxString::FromUTF8(tempProbe->sourceLabel)));
		} else {
			tempLbl->SetLabel("CPU Temp: N/A (open LibreHardwareMonitor / CoreTemp / HWiNFO if board hides ACPI)");
		}

		// Thermal auto-throttle algorithm (runs every 2s when temp sample refreshes)
		if ((*tickCounter % 4) == 0 && thermalChk->GetValue()) {
			const int maxTemp = thermalSpin->GetValue();
			uint64_t curMask = buildAffinityMask_.load();
			int activeBits = 0;
			for (int i = 0; i < shownThreads; ++i) {
				if (curMask & (uint64_t(1) << i)) ++activeBits;
			}
			if (curTemp < 0.0) {
				thermalStatusLbl->SetLabel(wxString::Format("Target <= %d C | Status: Waiting for temp sensor", maxTemp));
			} else if (curTemp >= static_cast<double>(maxTemp)) {
				if (activeBits > 1) {
					for (int i = shownThreads - 1; i >= 1; --i) {
						if (curMask & (uint64_t(1) << i)) {
							curMask &= ~(uint64_t(1) << i);
							--activeBits;
							break;
						}
					}
					buildAffinityMask_ = curMask;
					applyMaskToCheckboxes(curMask);
					applyAffinityToActiveJob();
				}
				thermalStatusLbl->SetLabel(wxString::Format("THROTTLING (%.1f >= %d C): %d / %d threads active",
					curTemp, maxTemp, activeBits, shownThreads));
			} else if (curTemp <= static_cast<double>(maxTemp - 5) && curMask != *userTargetMask) {
				for (int i = 0; i < shownThreads; ++i) {
					const uint64_t bit = uint64_t(1) << i;
					if ((*userTargetMask & bit) && !(curMask & bit)) {
						curMask |= bit;
						++activeBits;
						break;
					}
				}
				buildAffinityMask_ = curMask;
				applyMaskToCheckboxes(curMask);
				applyAffinityToActiveJob();
				thermalStatusLbl->SetLabel(wxString::Format("Recovering (%.1f <= %d C): %d / %d threads active",
					curTemp, maxTemp - 5, activeBits, shownThreads));
			} else {
				thermalStatusLbl->SetLabel(wxString::Format("Target <= %d C | Status: Normal (%.1f C)", maxTemp, curTemp));
			}
		} else if (!thermalChk->GetValue()) {
			thermalStatusLbl->SetLabel("Status: Auto-throttle disabled");
		}

		int allowedCount = 0;
		const uint64_t mask = buildAffinityMask_.load();
		for (int i = 0; i < shownThreads; ++i) {
			if (mask & (uint64_t(1) << i)) ++allowedCount;
			const double tp = thrPcts[static_cast<size_t>(i)];
			if (tp >= 0.0) {
				const int rounded = static_cast<int>(std::round(tp));
				(*threadRows)[static_cast<size_t>(i)].bar->SetValue(rounded);
				(*threadRows)[static_cast<size_t>(i)].pctLbl->SetLabel(wxString::Format("%3d%%", rounded));
			}
		}

		if (sysPct >= 0.0) {
			usageLbl->SetLabel(wxString::Format("Real-Time System CPU Usage: %.1f%%", sysPct));
			cpuBar->SetValue(static_cast<int>(std::round(sysPct)));
		} else {
			usageLbl->SetLabel("Real-Time System CPU Usage: N/A on this OS");
			cpuBar->SetValue(0);
		}
		jobsLbl->SetLabel(wxString::Format("Build Limit: %s (%d job(s)) | Affinity Allowed: %d / %d threads",
			pctCfg == 1 ? wxString("1 Core") : wxString::Format("%d%%", pctCfg), jobs, allowedCount, logical));

		const int freeThreads = (std::max)(0, logical - allowedCount);
		const int safeMax = (std::max)(1, logical - 1);
		const int canAdd = (std::max)(0, safeMax - jobs);
		headroomLbl->SetLabel(wxString::Format(
			"Free Threads via Affinity: %d | Job Headroom (1 free): +%d (max %d)",
			freeThreads, canAdd, safeMax));

		if (running_.load()) {
			std::string st;
			{
				std::lock_guard<std::mutex> lk(batchStageMu_);
				st = batchStageLabel_;
			}
			taskLbl->SetLabel(wxString::Format("Active Task: %s (%d/%d)",
				wxString::FromUTF8(st), batchDoneItems_.load(), batchTotalItems_.load()));
		} else {
			taskLbl->SetLabel("Active Task: Idle (ready)");
		}
	};

	metricsDetachBtn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		if (metricsFloatFrame_ || !metricsHost_ || !metricsContent_) return;
		metricsFloatFrame_ = new wxFrame(this, wxID_ANY, "Usage Metrics & Thread Affinity",
			wxDefaultPosition, wxSize(740, 560), wxDEFAULT_FRAME_STYLE);
		auto* fSizer = new wxBoxSizer(wxVERTICAL);
		metricsHost_->GetSizer()->Detach(metricsContent_);
		metricsContent_->Reparent(metricsFloatFrame_);
		fSizer->Add(metricsContent_, 1, wxEXPAND);
		metricsFloatFrame_->SetSizer(fSizer);
		metricsDetachBtn_->Hide();
		if (metricsPlaceholder_) metricsPlaceholder_->Show();
		metricsHost_->Layout();
		metricsFloatFrame_->Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) {
			reattachMetrics();
		});
		metricsFloatFrame_->Layout();
		metricsFloatFrame_->Show();
		metricsFloatFrame_->Raise();
	});

	hostSizer->Add(metricsContent_, 1, wxEXPAND);
	hostSizer->Add(metricsPlaceholder_, 1, wxEXPAND);
	metricsHost_->SetSizer(hostSizer);

	refreshMetrics();
	metricsTimer_.SetOwner(this);
	Bind(wxEVT_TIMER, [refreshMetrics](wxTimerEvent&) { refreshMetrics(); }, metricsTimer_.GetId());
	metricsTimer_.Start(500);

	return metricsHost_;
}

void DependencyDoctorPanel::onAbortClicked(wxCommandEvent&) {
	if (!running_.load()) return;
	cancelRequested_ = true;
	if (abortBtn_) abortBtn_->Enable(false);
	appendLogLine("[WARN] Abort requested - stopping active process...", 3);
	killActiveProcess();
}

void DependencyDoctorPanel::killActiveProcess() {
#ifdef _WIN32
	std::lock_guard<std::mutex> lk(activeProcMtx_);
	if (activeJob_) {
		TerminateJobObject(static_cast<HANDLE>(activeJob_), 1);
	}
#endif
}

int DependencyDoctorPanel::runCommandStreaming(const std::string& cmdLine, const std::string& workDir, std::string* capturedOut) {
#ifdef _WIN32
	SECURITY_ATTRIBUTES sa{};
	sa.nLength = sizeof(sa);
	sa.bInheritHandle = TRUE;

	HANDLE readPipe = nullptr;
	HANDLE writePipe = nullptr;
	if (!CreatePipe(&readPipe, &writePipe, &sa, 0)) return -1;
	SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0);

	STARTUPINFOW si{};
	si.cb = sizeof(si);
	si.dwFlags = STARTF_USESTDHANDLES;
	si.hStdOutput = writePipe;
	si.hStdError = writePipe;

	PROCESS_INFORMATION pi{};
	const wxString wCmd = wxString::FromUTF8(cmdLine);
	std::wstring cmdBuf = wCmd.ToStdWstring();
	std::error_code dirEc;
	const bool hasValidDir = !workDir.empty() && fs::is_directory(workDir, dirEc);
	const std::wstring wDir = hasValidDir ? wxString::FromUTF8(workDir).ToStdWstring() : std::wstring();

	const DWORD createFlags = CREATE_NO_WINDOW | (lowPriorityBuild_.load() ? BELOW_NORMAL_PRIORITY_CLASS : 0);
	BOOL ok = CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, TRUE,
		createFlags, nullptr, hasValidDir ? wDir.c_str() : nullptr, &si, &pi);
	if (!ok && GetLastError() == ERROR_FILE_NOT_FOUND && cmdLine.rfind("git ", 0) == 0) {
		const wchar_t* gitFallbacks[] = {
			L"C:\\Program Files\\Git\\cmd\\git.exe",
			L"C:\\Program Files (x86)\\Git\\cmd\\git.exe"
		};
		for (const wchar_t* fb : gitFallbacks) {
			if (fs::is_regular_file(fb, dirEc)) {
				std::wstring fbCmd = std::wstring(L"\"") + fb + L"\" " + wxString::FromUTF8(cmdLine.substr(4)).ToStdWstring();
				ok = CreateProcessW(nullptr, fbCmd.data(), nullptr, nullptr, TRUE,
					CREATE_NO_WINDOW, nullptr, hasValidDir ? wDir.c_str() : nullptr, &si, &pi);
				if (ok) break;
			}
		}
	}
	CloseHandle(writePipe);
	if (!ok) {
		const DWORD err = GetLastError();
		CloseHandle(readPipe);
		CallAfter([this, cmdLine, err]() {
			appendLogLine("[ERROR] Failed to launch (win32=" + std::to_string(err) + "): " + cmdLine, 4);
		});
		return -1;
	}

	HANDLE hJob = CreateJobObjectW(nullptr, nullptr);
	if (hJob) {
		JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli{};
		jeli.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
		const uint64_t mask = buildAffinityMask_.load();
		if (mask != 0) {
			DWORD_PTR procMask = 0, sysMask = 0;
			GetProcessAffinityMask(GetCurrentProcess(), &procMask, &sysMask);
			const DWORD_PTR masked = static_cast<DWORD_PTR>(mask) & (sysMask != 0 ? sysMask : static_cast<DWORD_PTR>(mask));
			if (masked != 0) {
				jeli.BasicLimitInformation.LimitFlags |= JOB_OBJECT_LIMIT_AFFINITY;
				jeli.BasicLimitInformation.Affinity = masked;
			}
		}
		SetInformationJobObject(hJob, JobObjectExtendedLimitInformation, &jeli, sizeof(jeli));
		if (AssignProcessToJobObject(hJob, pi.hProcess)) {
			std::lock_guard<std::mutex> lk(activeProcMtx_);
			activeJob_ = hJob;
			if (cancelRequested_.load()) {
				TerminateJobObject(hJob, 1);
			}
		} else {
			CloseHandle(hJob);
			hJob = nullptr;
		}
	}

	std::string pending;
	char buf[1024];
	DWORD bytesRead = 0;
	while (ReadFile(readPipe, buf, sizeof(buf) - 1, &bytesRead, nullptr) && bytesRead > 0) {
		buf[bytesRead] = '\0';
		if (capturedOut) *capturedOut += buf;
		pending += buf;
		size_t pos = 0;
		while ((pos = pending.find('\n')) != std::string::npos) {
			std::string line = pending.substr(0, pos);
			if (!line.empty() && line.back() == '\r') line.pop_back();
			pending.erase(0, pos + 1);
			if (!capturedOut) {
				if (running_.load()) {
					std::string t = line;
					while (!t.empty() && (t.back() == ' ' || t.back() == '\t')) t.pop_back();
					auto endsWithCi = [&](const char* suf) -> bool {
						const size_t sl = std::strlen(suf);
						if (t.size() < sl) return false;
						for (size_t k = 0; k < sl; ++k) {
							if (std::tolower(static_cast<unsigned char>(t[t.size() - sl + k])) != suf[k]) return false;
						}
						return true;
					};
					const bool isCompileLine = endsWithCi(".cpp") || endsWithCi(".cc") || endsWithCi(".cxx") || endsWithCi(".c")
						|| (t.find("Building CXX object ") != std::string::npos)
						|| (t.find("Building C object ") != std::string::npos);
					if (isCompileLine) {
						const int tot = batchTotalUnits_.load();
						if (tot > 1 && batchDoneUnits_.load() + 1 < tot) {
							++batchDoneUnits_;
						}
					}
				}
				CallAfter([this, line]() { appendLogLine(line, 0); });
			}
		}
	}
	if (!pending.empty() && !capturedOut) {
		CallAfter([this, pending]() { appendLogLine(pending, 0); });
	}

	WaitForSingleObject(pi.hProcess, INFINITE);
	DWORD exitCode = 0;
	GetExitCodeProcess(pi.hProcess, &exitCode);
	if (hJob) {
		std::lock_guard<std::mutex> lk(activeProcMtx_);
		if (activeJob_ == hJob) activeJob_ = nullptr;
		CloseHandle(hJob);
	}
	CloseHandle(pi.hProcess);
	CloseHandle(pi.hThread);
	CloseHandle(readPipe);
	return static_cast<int>(exitCode);
#else
	std::string fullCmd = cmdLine;
	std::error_code dirEc;
	if (!workDir.empty() && fs::is_directory(workDir, dirEc)) {
		fullCmd = "cd \"" + workDir + "\" && " + cmdLine;
	}
	fullCmd += " 2>&1";
	FILE* fp = popen(fullCmd.c_str(), "r");
	if (!fp) {
		CallAfter([this, cmdLine]() {
			appendLogLine("[ERROR] Failed to launch: " + cmdLine, 4);
		});
		return -1;
	}
	char buf[1024];
	std::string pending;
	while (fgets(buf, sizeof(buf), fp) != nullptr) {
		if (cancelRequested_.load()) break;
		if (capturedOut) *capturedOut += buf;
		pending += buf;
		size_t pos = 0;
		while ((pos = pending.find('\n')) != std::string::npos) {
			std::string line = pending.substr(0, pos);
			if (!line.empty() && line.back() == '\r') line.pop_back();
			pending.erase(0, pos + 1);
			if (!capturedOut) {
				CallAfter([this, line]() { appendLogLine(line, 0); });
			}
		}
	}
	if (!pending.empty() && !capturedOut) {
		CallAfter([this, pending]() { appendLogLine(pending, 0); });
	}
	const int status = pclose(fp);
	if (status == -1) return -1;
	return WIFEXITED(status) ? WEXITSTATUS(status) : status;
#endif
}

void DependencyDoctorPanel::setBusy(bool busy) {
	running_ = busy;
	if (scanBtn_) scanBtn_->Enable(!busy);
	if (checkVerBtn_) checkVerBtn_->Enable(!busy);
	if (downloadBtn_) downloadBtn_->Enable(!busy);
	if (buildBtn_) buildBtn_->Enable(!busy);
	if (applyEnvBtn_) applyEnvBtn_->Enable(!busy);
	if (abortBtn_) abortBtn_->Enable(busy);
	if (checkCompilersBtn_) checkCompilersBtn_->Enable(!busy);
	if (busy) {
		for (auto& [id, rb] : toolchainRadios_) rb->Enable(false);
	}
	else {
		updateToolchainControls();
	}
}

// ---------------------------------------------------------------------------
// Toolchain selection (docs/COMPILERS.md, tools\check_compilers.bat)
// ---------------------------------------------------------------------------

std::string DependencyDoctorPanel::toolchainsIniPath() const {
	// Same lookup order as tools/check_compilers.bat or tools/check_compilers.sh.
	const std::string custom = envValue("WXAC_TOOLCHAINS_INI");
	if (!custom.empty()) return custom;
#ifdef _WIN32
	const std::string localAppData = envValue("LOCALAPPDATA");
	if (!localAppData.empty()) return (fs::path(localAppData) / "wxAppCreator" / "toolchains.ini").string();
#else
	const std::string xdg = envValue("XDG_CONFIG_HOME");
	if (!xdg.empty()) return (fs::path(xdg) / "wxAppCreator" / "toolchains.ini").string();
	const std::string home = envValue("HOME");
	if (!home.empty()) return (fs::path(home) / ".config" / "wxAppCreator" / "toolchains.ini").string();
#endif
	return (fs::path(root_) / "tools" / "toolchains.ini").string();
}

void DependencyDoctorPanel::loadToolchainAvailability() {
#ifdef _WIN32
	const std::string defTc = "msvc";
#else
	const std::string defTc = "gcc";
#endif
	availableToolchains_.assign(1, defTc);
	const auto ini = readIniFile(toolchainsIniPath());
	for (const auto& t : kToolchains) {
		const std::string id = t.id;
		if (id == defTc) continue;
		const auto it = ini.find(id);
		if (it == ini.end()) continue;
		const auto found = it->second.find("found");
		const auto runnable = it->second.find("runnable");
		if (found != it->second.end() && found->second == "1"
			&& runnable != it->second.end() && runnable->second == "1") {
			availableToolchains_.push_back(id);
		}
	}
}

void DependencyDoctorPanel::updateToolchainControls() {
	for (auto& [id, rb] : toolchainRadios_) {
		const bool avail = std::find(availableToolchains_.begin(), availableToolchains_.end(), id) != availableToolchains_.end();
		rb->Enable(avail && !running_.load());
		const char* tip = "";
		for (const auto& t : kToolchains) {
			if (id == t.id) tip = t.tip;
		}
		rb->SetToolTip(wxString::FromUTF8(avail ? tip : kToolchainMissingTip));
		rb->SetValue(id == toolchain_);
	}
}

std::string DependencyDoctorPanel::effectiveLibsRoot() const {
	const std::string r = libsRoot();
	if (r.empty() || isDefaultToolchain(toolchain_)) return r;
	return r + "_" + toolchain_;
}

std::string DependencyDoctorPanel::toolchainArg() const {
	return isDefaultToolchain(toolchain_) ? std::string() : (" --toolchain " + toolchain_);
}

void DependencyDoctorPanel::setToolchain(const std::string& id) {
#ifdef _WIN32
	const std::string defTc = "msvc";
#else
	const std::string defTc = "gcc";
#endif
	std::string want = isKnownToolchain(id) ? id : defTc;
	if (std::find(availableToolchains_.begin(), availableToolchains_.end(), want) == availableToolchains_.end()) {
		appendLogLine("[WARN] Toolchain \"" + want + "\" was not found; using " + defTc + ". "
			"Use \"Check compilers\" after installing it.", 3);
		want = defTc;
	}
	const bool changed = (want != toolchain_);
	toolchain_ = want;
	updateToolchainControls();
	if (changed) scanAll();
}

void DependencyDoctorPanel::onToolchainRadio(const std::string& id) {
	if (id == toolchain_) return;
	toolchain_ = id;
	updateToolchainControls();
	if (cb_.onToolchainChanged) cb_.onToolchainChanged(toolchain_);
	appendLogLine("[OK] Toolchain: " + toolchain_ + (isDefaultToolchain(toolchain_) ? std::string()
		: " - libraries go to \"" + effectiveLibsRoot() + "\""), 2);
	scanAll();
}

void DependencyDoctorPanel::onCheckCompilersClicked(wxCommandEvent&) {
	if (running_.load()) {
		wxMessageBox("Another task is currently running.", "Dependency Doctor", wxOK | wxICON_INFORMATION, this);
		return;
	}
#ifdef _WIN32
	const fs::path script = fs::path(root_) / "tools" / "check_compilers.bat";
	const std::string cmd = "cmd /c \"\"" + script.string() + "\"\"";
#else
	const fs::path script = fs::path(root_) / "tools" / "check_compilers.sh";
	const std::string cmd = "bash \"" + script.string() + "\"";
#endif
	std::error_code ec;
	if (!fs::is_regular_file(script, ec)) {
		wxMessageBox("Not found: " + wxString::FromUTF8(script.string()), "Check compilers", wxOK | wxICON_ERROR, this);
		return;
	}
	if (worker_.joinable()) worker_.join();
	setBusy(true);
	const std::string workDir = (fs::path(root_) / "tools").string();
	appendLogLine("> " + cmd, 1);

	worker_ = std::thread([this, cmd, workDir]() {
		std::string out;
		const int rc = runCommandStreaming(cmd, workDir, &out);
		CallAfter([this, rc, out]() {
			loadToolchainAvailability();
			if (std::find(availableToolchains_.begin(), availableToolchains_.end(), toolchain_) == availableToolchains_.end()) {
#ifdef _WIN32
				const std::string defTc = "msvc";
#else
				const std::string defTc = "gcc";
#endif
				appendLogLine("[WARN] Toolchain " + toolchain_ + " is no longer available; using " + defTc + ".", 3);
				toolchain_ = defTc;
				if (cb_.onToolchainChanged) cb_.onToolchainChanged(toolchain_);
				scanAll();
			}
			setBusy(false);
			std::string avail;
			for (const auto& id : availableToolchains_) avail += (avail.empty() ? "" : ", ") + id;
			appendLogLine(rc == 0 ? ("[OK] Compiler check finished. Available: " + avail + ".")
				: ("[WARN] Compiler check returned " + std::to_string(rc) + ". Available: " + avail + "."), rc == 0 ? 2 : 3);
			showCompilerReport(out.empty()
				? std::string("Compiler check produced no output.")
				: out);
		});
	});
}

void DependencyDoctorPanel::showCompilerReport(const std::string& text) {
	wxDialog dlg(this, wxID_ANY, "Compilers / toolchains", wxDefaultPosition, wxSize(900, 560),
		wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
	auto* sizer = new wxBoxSizer(wxVERTICAL);
	std::string norm;
	norm.reserve(text.size());
	for (char c : text) {
		if (c != '\r') norm += c;
	}
	auto* txt = new wxTextCtrl(&dlg, wxID_ANY, wxString::FromUTF8(norm), wxDefaultPosition, wxDefaultSize,
		wxTE_MULTILINE | wxTE_READONLY | wxTE_DONTWRAP | wxHSCROLL);
	txt->SetFont(wxFont(wxFontInfo(9).Family(wxFONTFAMILY_TELETYPE)));
	sizer->Add(txt, 1, wxEXPAND | wxALL, 8);
	auto* btnRow = new wxBoxSizer(wxHORIZONTAL);
	btnRow->Add(new wxStaticText(&dlg, wxID_ANY,
		"Install hints can be selected and copied. Details: docs\\COMPILERS.md"), 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
	auto* copyBtn = new wxButton(&dlg, wxID_ANY, "Copy all");
	copyBtn->Bind(wxEVT_BUTTON, [txt](wxCommandEvent&) {
		if (wxTheClipboard->Open()) {
			wxTheClipboard->SetData(new wxTextDataObject(txt->GetValue()));
			wxTheClipboard->Close();
		}
	});
	btnRow->Add(copyBtn, 0, wxRIGHT, 6);
	btnRow->Add(new wxButton(&dlg, wxID_OK, "Close"), 0);
	sizer->Add(btnRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
	dlg.SetSizer(sizer);
	dlg.ShowModal();
}

bool DependencyDoctorPanel::isProcessElevated() {
#ifdef _WIN32
	HANDLE token = nullptr;
	if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
	TOKEN_ELEVATION elev{};
	DWORD sz = 0;
	const BOOL ok = GetTokenInformation(token, TokenElevation, &elev, sizeof(elev), &sz);
	CloseHandle(token);
	return ok && elev.TokenIsElevated != 0;
#else
	return (geteuid() == 0);
#endif
}

std::string DependencyDoctorPanel::readRegistryEnv(bool machineScope, const std::string& name) {
#ifdef _WIN32
	HKEY rootKey = machineScope ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
	const wchar_t* subKey = machineScope
		? L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment"
		: L"Environment";
	HKEY hKey = nullptr;
	if (RegOpenKeyExW(rootKey, subKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) return {};
	const std::wstring wName = wxString::FromUTF8(name).ToStdWstring();
	DWORD type = 0;
	DWORD bytes = 0;
	if (RegQueryValueExW(hKey, wName.c_str(), nullptr, &type, nullptr, &bytes) != ERROR_SUCCESS || bytes == 0) {
		RegCloseKey(hKey);
		return {};
	}
	std::wstring buf(bytes / sizeof(wchar_t), L'\0');
	if (RegQueryValueExW(hKey, wName.c_str(), nullptr, &type, reinterpret_cast<LPBYTE>(buf.data()), &bytes) != ERROR_SUCCESS) {
		RegCloseKey(hKey);
		return {};
	}
	RegCloseKey(hKey);
	while (!buf.empty() && buf.back() == L'\0') buf.pop_back();
	return wxString(buf).ToUTF8().data();
#else
	const std::string fromFile = readLinuxEnvVarFromFile(linuxEnvFilePath(machineScope), name);
	if (!fromFile.empty()) return fromFile;
	return machineScope ? std::string() : envValue(name.c_str());
#endif
}

bool DependencyDoctorPanel::writeRegistryEnv(bool machineScope, const std::string& name, const std::string& value, std::string& err) {
#ifdef _WIN32
	HKEY rootKey = machineScope ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
	const wchar_t* subKey = machineScope
		? L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment"
		: L"Environment";
	HKEY hKey = nullptr;
	const LONG openRc = RegOpenKeyExW(rootKey, subKey, 0, KEY_SET_VALUE, &hKey);
	if (openRc != ERROR_SUCCESS) {
		err = "RegOpenKeyExW failed (code " + std::to_string(openRc) + ")";
		return false;
	}
	const std::wstring wName = wxString::FromUTF8(name).ToStdWstring();
	const std::wstring wVal = wxString::FromUTF8(value).ToStdWstring();
	const DWORD bytes = static_cast<DWORD>((wVal.size() + 1) * sizeof(wchar_t));
	const LONG setRc = RegSetValueExW(hKey, wName.c_str(), 0, REG_SZ, reinterpret_cast<const BYTE*>(wVal.c_str()), bytes);
	RegCloseKey(hKey);
	if (setRc != ERROR_SUCCESS) {
		err = "RegSetValueExW failed (code " + std::to_string(setRc) + ")";
		return false;
	}
	SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, reinterpret_cast<LPARAM>(L"Environment"),
		SMTO_ABORTIFHUNG, 500, nullptr);
	return true;
#else
	const fs::path envFile = linuxEnvFilePath(machineScope);
	std::error_code ec;
	fs::create_directories(envFile.parent_path(), ec);
	std::vector<std::string> lines;
	const std::string prefix = "export " + name + "=";
	bool replaced = false;
	{
		std::ifstream in(envFile);
		std::string line;
		while (std::getline(in, line)) {
			if (trimAscii(line).rfind(prefix, 0) == 0) {
				if (!replaced) {
					lines.push_back(prefix + "\"" + value + "\"");
					replaced = true;
				}
			} else {
				lines.push_back(line);
			}
		}
	}
	if (!replaced) lines.push_back(prefix + "\"" + value + "\"");
	{
		std::ofstream out(envFile, std::ios::trunc);
		if (!out) {
			err = "Failed to write " + envFile.string();
			return false;
		}
		for (const auto& l : lines) out << l << "\n";
	}
	setenv(name.c_str(), value.c_str(), 1);
	if (!machineScope) ensureShellProfileSourcesEnv(envFile);
	return true;
#endif
}
