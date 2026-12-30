/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#pragma once

#include "Catalog.h"

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/dataview.h>
#include <wx/dialog.h>
#include <wx/gauge.h>
#include <wx/notebook.h>
#include <wx/panel.h>
#include <wx/radiobut.h>
#include <wx/scrolwin.h>
#include <wx/splitter.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/tglbtn.h>
#include <wx/timer.h>

#include <atomic>
#include <chrono>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

class DependencyDoctorPanel : public wxPanel {
public:
	struct Callbacks {
		std::function<void(const std::string&)> onLibsRootChanged;
		std::function<void(const std::string&)> onPrebuildsRootChanged;
		std::function<void()> onCatalogReloadRequested;
		std::function<void()> onRestartAsAdminRequested;
		std::function<void(wxPanel* logPane)> onDetachLogRequested;
		std::function<void(const std::string&)> onToolchainChanged; // "msvc", "ucrt64", ...
	};

	DependencyDoctorPanel(wxWindow* parent,
		const std::string& creatorRoot,
		const Engine::Catalog& catalog,
		const std::string& initialLibsRoot,
		Callbacks callbacks,
		const std::string& initialPrebuildsRoot = "");
	~DependencyDoctorPanel() override;

	void setCatalog(const Engine::Catalog& catalog);
	void setLibsRoot(const std::string& path);
	std::string libsRoot() const;
	void setPrebuildsRoot(const std::string& path);
	std::string prebuildsRoot() const;
	std::string effectivePrebuildsRoot() const;

	// Toolchain used to build the dependency libraries (see docs/COMPILERS.md).
	// "msvc" (default) or one of ucrt64, mingw32, clang64, clangarm64, llvm-mingw.
	// A toolchain that tools\check_compilers.bat did not find falls back to msvc.
	void setToolchain(const std::string& id);
	std::string toolchain() const { return toolchain_; }

	void applyTheme(bool isDark, const wxColour& winBg, const wxColour& ctrlBg, const wxColour& fg, const wxColour& accent);

	bool isLogDetached() const { return logDetached_; }
	void reattachLogPane();
	void appendLogLine(const std::string& line, int level = 0); // 0=normal, 1=cmd, 2=ok, 3=warn, 4=err
	bool isBusy() const { return running_.load(); }

private:
	struct LibRowState {
		std::string id;
		bool downloaded = false;
		bool built = false;
		std::string envVar;
		std::string globalVal;
		std::string userVal;
		std::string localVer;
		std::string remoteVer;
		std::string resolvedDir;
		std::string status;
	};

	void buildUi();
	wxWindow* createLibsTab(wxWindow* parent);
	wxWindow* createAddLibTab(wxWindow* parent);
	wxWindow* createUsageMetricsTab(wxWindow* parent);
	wxPanel* createLogPane(wxWindow* parent);

	void refreshAdminStatus();
	void scanAll();
	void populateTable();
	LibRowState inspectLibrary(const Engine::Library& lib) const;

	void onBrowseLibsRoot(wxCommandEvent& evt);
	void onBrowsePrebuildsRoot(wxCommandEvent& evt);
	void onScanClicked(wxCommandEvent& evt);
	void onCheckVersionsClicked(wxCommandEvent& evt);
	void onDownloadSelectedClicked(wxCommandEvent& evt);
	void onBuildSelectedClicked(wxCommandEvent& evt);
	void onApplyEnvVarsClicked(wxCommandEvent& evt);
	void onAbortClicked(wxCommandEvent& evt);
	void onSelectAllDl(wxCommandEvent& evt);
	void onSelectAllBuild(wxCommandEvent& evt);
	void onContextMenu(wxDataViewEvent& evt);
	void onSaveNewLibrary(wxCommandEvent& evt);
	void onCheckCompilersClicked(wxCommandEvent& evt);
	void onToolchainRadio(const std::string& id);

	std::string toolchainsIniPath() const;
	void loadToolchainAvailability();
	void updateToolchainControls();
	std::string effectiveLibsRoot() const; // <libs root> or <libs root>_<toolchain>
	std::string toolchainArg() const;      // "" for msvc, else " --toolchain <id>"
	void showCompilerReport(const std::string& text);

	void runBatchTasks(const std::vector<std::string>& libIds, bool doDownload, bool doBuild, bool force);
	void runVersionCheck(const std::vector<std::string>& libIds);
	void applyEnvVarsForLibs(const std::vector<std::string>& libIds);

	int runCommandStreaming(const std::string& cmdLine, const std::string& workDir, std::string* capturedOut = nullptr);
	void killActiveProcess();
	void setBusy(bool busy);

	static bool isProcessElevated();
	static std::string readRegistryEnv(bool machineScope, const std::string& name);
	static bool writeRegistryEnv(bool machineScope, const std::string& name, const std::string& value, std::string& err);

	std::string root_;
	Engine::Catalog catalog_;
	Callbacks cb_;

	wxSplitterWindow* splitter_ = nullptr;
	wxNotebook* subNotebook_ = nullptr;
	wxPanel* logPane_ = nullptr;
	wxToggleButton* trackLogBtn_ = nullptr;
	wxButton* detachLogBtn_ = nullptr;
	wxTextCtrl* logCtrl_ = nullptr;
	bool logDetached_ = false;
	bool trackLastLog_ = true;

	// Controls on Libraries tab
	wxTextCtrl* libsRootCtrl_ = nullptr;
	wxTextCtrl* prebuildsRootCtrl_ = nullptr;
	wxStaticText* adminStatusLbl_ = nullptr;
	wxButton* elevateBtn_ = nullptr;
	wxChoice* envScopeChoice_ = nullptr;
	wxChoice* cpuLimitChoice_ = nullptr;
	wxDataViewListCtrl* table_ = nullptr;
	wxButton* scanBtn_ = nullptr;
	wxButton* checkVerBtn_ = nullptr;
	wxButton* downloadBtn_ = nullptr;
	wxButton* buildBtn_ = nullptr;
	wxButton* applyEnvBtn_ = nullptr;
	wxButton* abortBtn_ = nullptr;
	wxButton* usageMetricsBtn_ = nullptr;
	wxPanel* metricsHost_ = nullptr;
	wxScrolledWindow* metricsContent_ = nullptr;
	wxPanel* metricsPlaceholder_ = nullptr;
	wxButton* metricsDetachBtn_ = nullptr;
	wxFrame* metricsFloatFrame_ = nullptr;
	void reattachMetrics();
	wxTimer metricsTimer_;
	wxGauge* batchProgressBar_ = nullptr;
	wxStaticText* batchProgressLbl_ = nullptr;
	wxTimer batchProgressTimer_;
	std::chrono::steady_clock::time_point batchStartTime_;
	std::atomic<int> batchTotalUnits_{ 0 };
	std::atomic<int> batchDoneUnits_{ 0 };
	std::atomic<int> batchTotalItems_{ 0 };
	std::atomic<int> batchDoneItems_{ 0 };
	std::mutex batchStageMu_;
	std::string batchStageLabel_;
	wxButton* checkCompilersBtn_ = nullptr;
	std::vector<std::pair<std::string, wxRadioButton*>> toolchainRadios_;
#ifdef _WIN32
	std::vector<std::string> availableToolchains_{ "msvc" };
	std::string toolchain_ = "msvc";
#else
	std::vector<std::string> availableToolchains_{ "gcc" };
	std::string toolchain_ = "gcc";
#endif
	std::atomic<bool> lowPriorityBuild_{ true };
	std::atomic<uint64_t> buildAffinityMask_{ 0 };

	int selectedCpuPercent() const;
	int selectedBuildJobs() const;
	void applyAffinityToActiveJob();
	void openUsageMetricsWindow();
	void updateBatchProgressUi();

	// Controls on Add / Register Library tab
	wxTextCtrl* addIdCtrl_ = nullptr;
	wxTextCtrl* addNameCtrl_ = nullptr;
	wxTextCtrl* addVerCtrl_ = nullptr;
	wxTextCtrl* addLicenseCtrl_ = nullptr;
	wxTextCtrl* addUrlCtrl_ = nullptr;
	wxTextCtrl* addEnvCtrl_ = nullptr;
	wxTextCtrl* addFolderCtrl_ = nullptr;
	wxTextCtrl* addIncCtrl_ = nullptr;
	wxTextCtrl* addLibDirCtrl_ = nullptr;
	wxChoice* addBuildTypeChoice_ = nullptr;
	wxChoice* addLinkChoice_ = nullptr;
	wxTextCtrl* addLibsCtrl_ = nullptr;
	wxTextCtrl* addSysLibsCtrl_ = nullptr;
	wxTextCtrl* addCmakeArgsCtrl_ = nullptr;
	wxTextCtrl* addModesCtrl_ = nullptr;
	wxCheckBox* addModuleCheck_ = nullptr;
	wxTextCtrl* addModCatCtrl_ = nullptr;
	wxTextCtrl* addModDescCtrl_ = nullptr;
	bool addEnvEdited_ = false;
	bool addFolderEdited_ = false;

	std::vector<LibRowState> rows_;
	std::atomic<bool> running_{ false };
	std::atomic<bool> cancelRequested_{ false };
	std::thread worker_;
	std::mutex activeProcMtx_;
	void* activeJob_ = nullptr;

	// Theme colors for log highlighting
	bool isDark_ = false;
	wxColour logBg_;
	wxColour logFg_;
	wxColour accentColor_{ 56, 189, 248 };
};
