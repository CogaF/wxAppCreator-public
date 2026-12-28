/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#include "Catalog.h"
#include "WizardFrame.h"

#include <wx/app.h>
#include <wx/image.h>
#include <wx/stdpaths.h>

#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

namespace {

	std::string findCreatorRoot() {
		std::error_code ec;
		const std::string exePath = wxStandardPaths::Get().GetExecutablePath().ToStdString();
		for (fs::path base : { fs::current_path(ec), fs::path(exePath).parent_path() }) {
			fs::path cur = base;
			for (int i = 0; i < 6; ++i) {
				if (fs::is_directory(cur / "skeleton", ec) && fs::is_directory(cur / "libraries", ec))
					return cur.string();
				if (!cur.has_parent_path() || cur == cur.parent_path()) break;
				cur = cur.parent_path();
			}
		}
		return ".";
	}

#if wxCHECK_VERSION(3, 3, 0)
	std::string readSavedTheme() {
		const std::string exe = wxStandardPaths::Get().GetExecutablePath().ToStdString();
		std::ifstream f(fs::path(exe).parent_path() / "wxAppCreator.cfg");
		std::string line;
		while (std::getline(f, line)) {
			if (line.rfind("theme=", 0) == 0) {
				std::string v = line.substr(6);
				while (!v.empty() && (v.back() == '\r' || v.back() == '\n' || v.back() == ' ')) v.pop_back();
				return v;
			}
		}
		return "system";
	}
#endif

} // namespace

class CreatorApp : public wxApp {
public:
	bool OnInit() override {
		wxInitAllImageHandlers();
#if wxCHECK_VERSION(3, 3, 0)
		const std::string theme = readSavedTheme();
		if (theme == "dark") SetAppearance(Appearance::Dark);
		else if (theme == "light") SetAppearance(Appearance::Light);
		else SetAppearance(Appearance::System);
#endif
		const std::string root = findCreatorRoot();
		Engine::Catalog cat = Engine::LoadCatalog(root);
		auto* frame = new WizardFrame(root, std::move(cat));

		bool openDoctor = false;
		std::string initialLibsRoot;
		for (int i = 1; i < argc; ++i) {
			const std::string arg = wxString(argv[i]).ToStdString();
			if (arg == "--doctor") {
				openDoctor = true;
			} else if (arg == "--libs-root" && i + 1 < argc) {
				initialLibsRoot = wxString(argv[++i]).ToStdString();
			} else if (arg.rfind("--libs-root=", 0) == 0) {
				initialLibsRoot = arg.substr(12);
			}
		}

		frame->Show(true);
		if (openDoctor) {
			frame->openDependencyDoctor(initialLibsRoot);
		}
		return true;
	}
};

wxIMPLEMENT_APP(CreatorApp);
