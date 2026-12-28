/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#include "Catalog.h"
#include "Generator.h"
#include "ProjectConfigJson.h"

#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

	void printUsage() {
		std::cout <<
			"wxappcreator-cli - command-line project generator\n\n"
			"Usage:\n"
			"  wxappcreator-cli [options]\n\n"
			"Options:\n"
			"  --root <dir>          creator root (defaults to auto-detected repo root)\n"
			"  --config <file.json>  load ProjectConfig JSON\n"
			"  --preset <name>       load presets/<name>.json\n"
			"  --name <appName>      application display name\n"
			"  --id <identifier>     project/solution identifier\n"
			"  --dest <dir>          output folder\n"
			"  --license <spdx>      e.g. LicenseRef-Proprietary, MIT, LGPL-3.0-or-later\n"
			"  --holder <name>       copyright holder\n"
			"  --author <name>       author name\n"
			"  --builds <list>       comma-separated Config|Platform (e.g. Debug|x64,Release|x64)\n"
			"  --dry-run             plan generation without writing files\n"
			"  --upgrade <dir>       upgrade an existing project from wxappcreator.lock\n"
			"  --doctor              check library environment variables\n"
			"  --deps-root <dir>     scan a single dependency bundle folder (e.g. lib_dependencies)\n"
			"  --save-config <file>  save resolved config to JSON\n"
			"  --list-libs           list available libraries\n"
			"  --list-modules        list available modules\n"
			"  --list-presets        list available presets\n"
			"  -h, --help            show this help\n";
	}

	std::string findCreatorRoot(const char* argv0) {
		std::error_code ec;
		fs::path cur = fs::current_path(ec);
		for (int i = 0; i < 6; ++i) {
			if (fs::is_directory(cur / "skeleton", ec) && fs::is_directory(cur / "libraries", ec))
				return cur.string();
			if (!cur.has_parent_path() || cur == cur.parent_path()) break;
			cur = cur.parent_path();
		}
		if (argv0) {
			cur = fs::absolute(fs::path(argv0), ec).parent_path();
			for (int i = 0; i < 6; ++i) {
				if (fs::is_directory(cur / "skeleton", ec) && fs::is_directory(cur / "libraries", ec))
					return cur.string();
				if (!cur.has_parent_path() || cur == cur.parent_path()) break;
				cur = cur.parent_path();
			}
		}
		return ".";
	}

	void parseBuilds(const std::string& csv, std::vector<Engine::BuildTarget>& out) {
		out.clear();
		std::istringstream ss(csv);
		std::string item;
		while (std::getline(ss, item, ',')) {
			const size_t bar = item.find('|');
			if (bar != std::string::npos)
				out.push_back({ item.substr(0, bar), item.substr(bar + 1) });
		}
	}

} // namespace

int main(int argc, char** argv) {
	const std::string exeArg = argc > 0 ? argv[0] : "";
	std::string root = findCreatorRoot(argc > 0 ? argv[0] : nullptr);
	std::string configPath;
	std::string presetName;
	std::string savePath;
	std::string upgradeDir;
	std::string depsRoot;
	bool listLibs = false;
	bool listModules = false;
	bool listPresets = false;
	bool runDoctor = false;

	Engine::ProjectConfig cfg;
	bool setDryRun = false;
	std::string ovName, ovId, ovDest, ovLic, ovHolder, ovAuthor, ovBuilds;

	bool explicitDepsRoot = false;
	for (int i = 1; i < argc; ++i) {
		const std::string a = argv[i];
		auto need = [&](const char* opt) -> std::string {
			if (i + 1 >= argc) {
				std::cerr << "Missing value for " << opt << "\n";
				std::exit(2);
			}
			return argv[++i];
		};
		if (a == "-h" || a == "--help") { printUsage(); return 0; }
		else if (a == "--root") root = need("--root");
		else if (a == "--config") configPath = need("--config");
		else if (a == "--preset") presetName = need("--preset");
		else if (a == "--name") ovName = need("--name");
		else if (a == "--id") ovId = need("--id");
		else if (a == "--dest") ovDest = need("--dest");
		else if (a == "--license") ovLic = need("--license");
		else if (a == "--holder") ovHolder = need("--holder");
		else if (a == "--author") ovAuthor = need("--author");
		else if (a == "--builds") ovBuilds = need("--builds");
		else if (a == "--dry-run") setDryRun = true;
		else if (a == "--upgrade") upgradeDir = need("--upgrade");
		else if (a == "--doctor") runDoctor = true;
		else if (a == "--deps-root") { depsRoot = need("--deps-root"); explicitDepsRoot = true; }
		else if (a == "--save-config") savePath = need("--save-config");
		else if (a == "--list-libs") listLibs = true;
		else if (a == "--list-modules") listModules = true;
		else if (a == "--list-presets") listPresets = true;
		else {
			std::cerr << "Unknown option: " << a << "\n";
			return 2;
		}
	}

	const Engine::Catalog cat = Engine::LoadCatalog(root);
	for (const auto& e : cat.errors) std::cerr << "Catalog error: " << e << "\n";

	if (depsRoot.empty()) depsRoot = Engine::FindBundledDependenciesRoot(root, exeArg);
	if (!depsRoot.empty() && runDoctor) {
		Engine::ScanDependenciesRoot(cat, cfg, depsRoot);
	}

	if (runDoctor) {
		for (const auto& e : Engine::CheckEnvironment(cat, cfg)) {
			std::cout << e.libraryId << " (" << (e.envVar.empty() ? "-" : e.envVar) << "): "
				<< (e.found ? ("OK -> " + e.value) : (e.value.empty() ? "NOT SET" : ("MISSING -> " + e.value)))
				<< "\n";
		}
		return 0;
	}

	if (!upgradeDir.empty()) {
		const Engine::GenerateReport rep = Engine::UpgradeProject(cat, root, upgradeDir, setDryRun);
		for (const auto& e : rep.errors) std::cerr << "Error: " << e << "\n";
		if (!rep.ok) return 1;
		std::cout << (setDryRun ? "[Dry-run] " : "") << "Upgraded files: " << rep.files.size() << "\n";
		return 0;
	}

	if (listLibs) {
		for (const auto& [id, lib] : cat.libraries) {
			std::cout << id << " (" << lib.name << " " << lib.version << ", " << lib.license
				<< ", env: " << lib.envVar << ")\n";
		}
		return 0;
	}
	if (listModules) {
		if (cat.modules.empty()) std::cout << "(no modules defined yet)\n";
		for (const auto& [id, mod] : cat.modules) {
			std::cout << id << " [" << mod.category << "] - " << mod.name << "\n";
		}
		return 0;
	}
	if (listPresets) {
		const fs::path pdir = fs::path(root) / "presets";
		std::error_code ec;
		if (fs::is_directory(pdir, ec)) {
			for (const auto& e : fs::directory_iterator(pdir, ec)) {
				if (e.is_regular_file() && e.path().extension() == ".json")
					std::cout << e.path().stem().string() << "\n";
			}
		}
		return 0;
	}

	if (!presetName.empty()) {
		const fs::path p = fs::path(root) / "presets" / (presetName + ".json");
		std::string reason;
		if (!Engine::LoadProjectConfigFile(p.string(), cfg, reason)) {
			std::cerr << "Preset error: " << reason << "\n";
			return 1;
		}
	}
	if (!configPath.empty()) {
		std::string reason;
		if (!Engine::LoadProjectConfigFile(configPath, cfg, reason)) {
			std::cerr << "Config error: " << reason << "\n";
			return 1;
		}
	}

	if (!depsRoot.empty() && (explicitDepsRoot || cfg.deps.empty())) {
		Engine::ScanDependenciesRoot(cat, cfg, depsRoot);
	}

	if (!ovName.empty()) cfg.appName = ovName;
	if (!ovId.empty()) cfg.identifier = ovId;
	if (!ovDest.empty()) cfg.destination = ovDest;
	if (!ovLic.empty()) cfg.licenseSpdx = ovLic;
	if (!ovHolder.empty()) cfg.holder = ovHolder;
	if (!ovAuthor.empty()) cfg.author = ovAuthor;
	if (!ovBuilds.empty()) parseBuilds(ovBuilds, cfg.builds);
	if (setDryRun) cfg.dryRun = true;

	if (!savePath.empty()) {
		std::string reason;
		if (!Engine::SaveProjectConfigFile(savePath, cfg, reason)) {
			std::cerr << "Save error: " << reason << "\n";
			return 1;
		}
		std::cout << "Saved config: " << savePath << "\n";
	}

	const Engine::GenerateReport rep = Engine::Generate(cat, root, cfg);
	for (const auto& w : rep.warnings) std::cout << "Warning: " << w << "\n";
	for (const auto& e : rep.errors) std::cerr << "Error: " << e << "\n";
	if (!rep.ok) return 1;

	std::cout << (cfg.dryRun ? "[Dry-run] " : "") << "Files: " << rep.files.size()
		<< ", Libraries: " << rep.resolution.libraries.size()
		<< ", Modules: " << rep.resolution.modules.size() << "\n";
	if (cfg.dryRun) {
		for (const auto& f : rep.files) std::cout << "  " << f << "\n";
	}
	if (!rep.envCommands.empty()) {
		std::cout << "Environment commands:\n";
		for (const auto& cmd : rep.envCommands) std::cout << "  " << cmd << "\n";
	}
	return 0;
}
