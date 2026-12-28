/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#pragma once

#include "Catalog.h"
#include "DependencyDoctorPanel.h"
#include "Generator.h"

#include <wx/aui/aui.h>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/frame.h>
#include <wx/listbox.h>
#include <wx/panel.h>
#include <wx/scrolwin.h>
#include <wx/simplebook.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#include <map>
#include <string>
#include <vector>

class WizardFrame : public wxFrame {
public:
	WizardFrame(const std::string& creatorRoot, Engine::Catalog catalog);
	void openDependencyDoctor(const std::string& initialLibsRoot = {});

private:
	void buildMenus();
	void buildUi();
	wxWindow* createIdentityPage(wxWindow* parent);
	wxWindow* createBuildsPage(wxWindow* parent);
	wxWindow* createModulesPage(wxWindow* parent);
	wxWindow* createLanguagesPage(wxWindow* parent);
	wxWindow* createThemesPage(wxWindow* parent);
	wxWindow* createLicensePage(wxWindow* parent);
	wxWindow* createDependenciesPage(wxWindow* parent);
	wxWindow* createGitInstallerPage(wxWindow* parent);
	wxWindow* createPreviewPage(wxWindow* parent);

	void loadConfigToUi();
	void readUiToConfig();
	void loadUiPrefs();
	void saveUiPrefs() const;
	void applyUiTheme();
	void restartApp();
	void restartAsAdmin();
	void reloadCatalogFromDisk();
	void refreshModulesSummary();
	void selectLibraryNode(const std::string& libKey);
	void syncLibraryChecksFromModules();
	void refreshLibraryInstallBadges();
	void applyModulesFilter();
	void refreshThemePreview();
	void refreshLicenseSummary();
	void refreshDepsWarning();
	void scanBundleAndApply(const std::string& folder, bool showSummary);
	void runGenerate(bool dryRun);
	void onDoctor();
	void onAbout();

	void onStepChanged(wxCommandEvent& evt);
	void onBack(wxCommandEvent& evt);
	void onNext(wxCommandEvent& evt);
	void onPresetSelected(wxCommandEvent& evt);
	void onLoadJson(wxCommandEvent& evt);
	void onSaveJson(wxCommandEvent& evt);
	void onBrowseDest(wxCommandEvent& evt);
	void onAppNameChanged(wxCommandEvent& evt);
	void onBuildsQuick(wxCommandEvent& evt);
	void onModuleToggled(wxCommandEvent& evt);
	void onDryRun(wxCommandEvent& evt);
	void onGenerate(wxCommandEvent& evt);
	bool validateRequiredFields(bool requireDestination);
	void setFieldError(wxTextCtrl* ctrl, const wxString& hint);
	void clearFieldError(wxTextCtrl* ctrl, const wxString& defaultHint);
	void clearAllFieldErrors();

	struct DepRowControls {
		std::string libId;
		wxButton* checkBtn = nullptr;
		wxChoice* modeChoice = nullptr;
		wxChoice* linkChoice = nullptr;
		wxTextCtrl* envCtrl = nullptr;
		wxChoice* scopeChoice = nullptr;
		wxTextCtrl* folderCtrl = nullptr;
		wxTextCtrl* srcPathCtrl = nullptr;
		wxButton* browseSrcBtn = nullptr;
	};

	std::string root_;
	Engine::Catalog catalog_;
	Engine::ProjectConfig cfg_;
	bool idManuallyEdited_ = false;
	std::string uiTheme_ = "system";
	std::string uiAccentHex_ = "#38BDF8";
	std::string libsRootPref_;
	std::string prebuildsRootPref_;
	std::string depsToolchainPref_ = "msvc"; // wxAppCreator.cfg deps_toolchain= (Dependency Doctor)

	wxAuiNotebook* mainNotebook_ = nullptr;
	wxPanel* creatorPage_ = nullptr;
	DependencyDoctorPanel* doctorPanel_ = nullptr;
	wxPanel* detachedLogPane_ = nullptr;

	wxChoice* presetChoice_ = nullptr;
	wxChoice* uiThemeChoice_ = nullptr;
	wxChoice* uiToneChoice_ = nullptr;
	wxPanel* accentStrip_ = nullptr;
	wxListBox* stepList_ = nullptr;
	wxSimplebook* book_ = nullptr;
	wxButton* backBtn_ = nullptr;
	wxButton* nextBtn_ = nullptr;

	// Identity
	wxWindow* identityPage_ = nullptr;
	wxStaticText* identityErrorLbl_ = nullptr;
	wxTextCtrl* appNameCtrl_ = nullptr;
	wxTextCtrl* idCtrl_ = nullptr;
	wxTextCtrl* destCtrl_ = nullptr;
	wxTextCtrl* authorCtrl_ = nullptr;
	wxTextCtrl* holderCtrl_ = nullptr;
	wxTextCtrl* contactCtrl_ = nullptr;
	wxTextCtrl* websiteCtrl_ = nullptr;
	wxTextCtrl* issuesCtrl_ = nullptr;
	wxTextCtrl* devPageCtrl_ = nullptr;
	wxTextCtrl* descCtrl_ = nullptr;
	wxTextCtrl* iconTopCtrl_ = nullptr;
	wxTextCtrl* iconBottomCtrl_ = nullptr;

	// Builds / OS / IDEs
	std::map<std::string, wxCheckBox*> osChecks_;
	std::map<std::string, wxCheckBox*> ideChecks_;
	std::vector<wxCheckBox*> buildChecks_;

	// Modules (Libraries on left -> tied modules on right)
	std::map<std::string, wxCheckBox*> moduleChecks_;
	std::map<std::string, wxCheckBox*> libChecks_;
	std::map<std::string, wxPanel*> libRowPanels_;
	std::map<std::string, wxStaticText*> libStatusLabels_;
	wxScrolledWindow* libsScroll_ = nullptr;
	wxScrolledWindow* modulesRightScroll_ = nullptr;
	wxTextCtrl* modulesFilterCtrl_ = nullptr;
	wxCheckBox* showAllModulesCheck_ = nullptr;
	wxStaticText* libDetailHeader_ = nullptr;
	std::string selectedLibKey_ = "__core__";
	wxTextCtrl* moduleStatusCtrl_ = nullptr;

	// Languages
	std::map<std::string, wxCheckBox*> langChecks_;
	wxTextCtrl* extraLangsCtrl_ = nullptr;

	// Themes
	wxChoice* themeChoice_ = nullptr;
	wxTextCtrl* accentCtrl_ = nullptr;
	wxPanel* themePreviewPanel_ = nullptr;
	wxStaticText* themePreviewLabel_ = nullptr;

	// Licence
	wxChoice* licenseChoice_ = nullptr;
	wxTextCtrl* yearCtrl_ = nullptr;
	wxTextCtrl* licenseStatusCtrl_ = nullptr;

	// Dependencies
	wxCheckBox* useSharedRootCheck_ = nullptr;
	wxTextCtrl* sharedRootCtrl_ = nullptr;
	wxButton* browseSharedBtn_ = nullptr;
	wxButton* scanBundleBtn_ = nullptr;
	wxStaticText* depsAdminWarn_ = nullptr;
	std::vector<DepRowControls> depRows_;

	// Git / Installer / Demo
	wxCheckBox* installerCheck_ = nullptr;
	wxCheckBox* demoProjectCheck_ = nullptr;
	wxTextCtrl* installerEnvCtrl_ = nullptr;
	wxTextCtrl* installerFolderCtrl_ = nullptr;
	wxTextCtrl* branchCtrl_ = nullptr;
	wxTextCtrl* gitignoreCtrl_ = nullptr;

	// Preview
	wxTextCtrl* previewCtrl_ = nullptr;
};
