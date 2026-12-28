/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#pragma once

#include "Catalog.h"
#include "Resolver.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

/*!
 * \file Generator.h
 * \brief Generates a ready-to-build project from skeleton/, modules/, and a ProjectConfig.
 * Supports a dry-run mode (returns the file list and warnings without writing to disk).
 */
namespace Engine {

	/*! \brief One Visual Studio build configuration + platform pair. */
	struct BuildTarget {
		std::string config;   /*!< "Debug", "Release", "Debug_DLL", "Release_DLL" */
		std::string platform; /*!< "x64", "Win32" */
	};

	/*! \brief How one chosen library is wired into the generated project. */
	struct DepSetting {
		ProvideMode mode = ProvideMode::EnvVarExisting;
		std::string envVar;       /*!< empty = use library default */
		bool machineScope = false;/*!< true = machine-wide env var (needs admin rights) */
		std::string folder;       /*!< empty = use library default under dependencies\ */
		std::string sharedRoot;   /*!< optional shared folder instead of <project>\dependencies\ */
		std::string linkMode;     /*!< "", "default", "dynamic", "static" (podofo defaults to "dynamic") */
		std::string sourcePath;   /*!< exact folder where binaries/sources live (when empty, uses %envVar%) */
	};

	/*! \brief Complete configuration for one generated project. */
	struct ProjectConfig {
		std::string appName;      /*!< "Reactor Control" */
		std::string identifier;   /*!< "ReactorControl" (letters/digits/underscore) */
		std::string destination;  /*!< output folder */

		std::vector<std::string> targetOS = { "windows" }; /*!< "windows", "linux", "macos" */
		std::vector<std::string> ides = { "vs" };          /*!< "vs", "vscode", "codeblocks", "cmake" */
		std::vector<BuildTarget> builds; /*!< empty = all 8 (x64+Win32 x 4 configs) */

		std::string holder;       /*!< copyright holder */
		std::string author;
		std::string contact;
		std::string description;
		std::string website;
		std::string issues;
		std::string developerPage;
		std::string year = "2026";
		std::string licenseSpdx = "LicenseRef-Proprietary";

		std::string iconTop;
		std::string iconBottom;

		std::vector<std::string> modules;   /*!< empty = DefaultSelection(catalog) */
		std::vector<std::string> languages; /*!< e.g. {"en", "it"} */
		std::string theme = "system";       /*!< "system", "light", "dark" */
		std::string accentHex = "#2563EB";

		std::map<std::string, DepSetting> deps; /*!< overrides per library id */

		bool includeInstaller = true;
		std::string installerEnvVar = "WXAPPTEMPLATE_KIT";
		std::string installerKitFolder = "wxAppTemplateKit";

		bool includeDemoProject = true; /*!< generates companion libsDemo project + src_demo/ (non-strict) */

		std::string branch = "main";
		std::vector<std::string> extraGitignore;

		std::string libsRoot;      /*!< optional Libs Root folder for Dependency Doctor / builds */
		std::string prebuildsRoot; /*!< optional PreBuilds Root folder (empty = <libsRoot>/preBuilds) */

		bool dryRun = false;
	};

	/*! \brief Outcome of Generate(). */
	struct GenerateReport {
		bool ok = false;
		Resolution resolution;
		std::vector<std::string> errors;
		std::vector<std::string> warnings;
		std::vector<std::string> files;       /*!< relative paths created (or planned in dryRun) */
		std::vector<std::string> envCommands; /*!< commands to set requested env vars */
	};

	/*! \brief All 8 standard Visual Studio build targets. */
	const std::vector<BuildTarget>& AllBuildTargets();

	/*! \brief Validates cfg and generates (or dry-runs) the project from creatorRoot. */
	GenerateReport Generate(const Catalog& catalog, const std::string& creatorRoot, const ProjectConfig& cfg);

	/*! \brief One library's status from CheckEnvironment() or VerifyLibrary(). */
	struct DoctorEntry {
		std::string libraryId;
		std::string envVar;
		std::string value;
		bool found = false;
		bool hasInclude = false;
		bool hasLib = false;
		uint64_t totalBytes = 0;
		size_t fileCount = 0;
		std::string detail;
	};

	/*! \brief Checks one library's path (sourcePath or envVar) for include/ and lib/ correctness and size. */
	DoctorEntry VerifyLibrary(const Catalog& catalog, const std::string& libId, const DepSetting& ds);

	/*! \brief Checks environment variables and fallback folders for resolved libraries. */
	std::vector<DoctorEntry> CheckEnvironment(const Catalog& catalog, const ProjectConfig& cfg);

	/*! \brief Size and time estimate before copying libraries in binaries/sources mode. */
	struct BinaryCopyEstimate {
		uint64_t totalBytes = 0;
		size_t totalFiles = 0;
		double estimatedSeconds = 0.0;
		std::vector<DoctorEntry> libraries;
	};

	/*! \brief Computes total files, bytes, and estimated copy time for libraries in Binaries/Sources mode. */
	BinaryCopyEstimate EstimateBinaryCopy(const Catalog& catalog, const ProjectConfig& cfg);

	/*! \brief Outcome of scanning a single bundle folder (e.g. lib_dependencies) for known libraries. */
	struct ScanBundleReport {
		std::string root;
		std::vector<std::string> foundLibs;
		std::vector<std::string> missingLibs;
	};

	/*! \brief Scans bundleRoot for matching library subfolders and wires cfg.deps (sharedRoot, folder, sourcePath). */
	ScanBundleReport ScanDependenciesRoot(const Catalog& catalog, ProjectConfig& cfg, const std::string& bundleRoot);

	/*! \brief Locates a bundled 'lib_dependencies' directory next to the executable, creatorRoot, or working directory. */
	std::string FindBundledDependenciesRoot(const std::string& creatorRoot, const std::string& exePath = "");

	/*! \brief Upgrades an existing generated project using its wxappcreator.lock (updates props, notices, module files, lock). */
	GenerateReport UpgradeProject(const Catalog& catalog, const std::string& creatorRoot,
		const std::string& projectDir, bool dryRun = false);

}
