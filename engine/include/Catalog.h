/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#pragma once

#include <map>
#include <string>
#include <vector>

/*!
 * \file Catalog.h
 * \brief What can go into a project: the third-party libraries (libraries/<id>.json) and the modules
 * (modules/<id>/module.json) of the creator, read from disk with every problem reported (never throws).
 */
namespace Engine {

	/*! \brief How a library is provided to the generated project. */
	enum class ProvideMode {
		EnvVarExisting, /*!< use existing environment variable already set on the PC */
		EnvVarSet,      /*!< create/set the environment variable (User or Machine) */
		Binaries,       /*!< prebuilt headers + .lib/.dll copied into the project */
		Sources,        /*!< sources copied into the project (built with it) */
		Submodule,      /*!< git submodule */
		Vcpkg           /*!< vcpkg manifest mode */
	};

	/*! \brief "envvar", "binaries", ... ; false if text is not a mode. */
	bool ParseProvideMode(const std::string& text, ProvideMode& out);
	/*! \brief The text form of a mode ("envvar", ...). */
	const char* ToString(ProvideMode mode);

	/*! \brief A third-party library (libraries/<id>.json). */
	struct Library {
		std::string id;              /*!< "wxwidgets", "sqlite3mc", ... (the file name) */
		std::string name;            /*!< "wxWidgets" */
		std::string version;         /*!< tested version, "3.3.3" */
		std::string license;         /*!< SPDX identifier, "LGPL-2.0-or-later WITH WxWindows-exception-3.1" */
		std::string url;             /*!< home page */
		std::string envVar;          /*!< default environment variable, "WXWIN" */
		std::string folder;          /*!< default folder name under dependencies\, "wxWidgets-3.3.3" */
		std::string includeDir;      /*!< relative to the library root, "include" */
		std::string libDir;          /*!< relative to the library root, may hold $(Platform) / $(Configuration) */
		std::string defaultLink = "default"; /*!< "default", "dynamic", or "static" */
		std::string buildType;       /*!< optional: "", "cmake", "header-only", "custom" */
		std::string cmakeArgs;       /*!< optional extra CMake arguments for generic builds */
		bool x64Only = false;        /*!< true if 64-bit (x64) only and omitted from 32-bit (Win32) builds */
		std::vector<std::string> libs;     /*!< link libraries */
		std::vector<std::string> dlls;     /*!< DLLs copied next to the exe (DLL builds) */
		std::vector<std::string> deps; /*!< other library ids it needs (PoDoFo -> zlib, ...) */
		std::vector<std::string> systemLibs; /*!< Windows system libraries needed when linking */
		std::vector<ProvideMode> modes;    /*!< supported ways to provide it; the first is the default */
		std::string sourceFile;      /*!< the .json it was read from */
	};

	/*! \brief An optional piece of the generated application (modules/<id>/module.json). */
	struct Module {
		std::string id;              /*!< "pdf" (the folder name) */
		std::string name;            /*!< "PDF output" */
		std::string category;        /*!< page grouping: "Database", "GUI", "Data", ... */
		std::string description;     /*!< one or two lines for the wizard */
		std::string group;           /*!< modules of one group exclude each other ("sqlite-backend") */
		bool selectedByDefault = true;
		bool required = false;       /*!< always part of the project (the core) */
		std::vector<std::string> deps;  /*!< module ids */
		std::vector<std::string> conflicts; /*!< module ids */
		std::vector<std::string> libraries; /*!< library ids */
		std::vector<std::string> files;     /*!< relative to the module folder, copied into the project */
		std::vector<std::string> defines;   /*!< preprocessor symbols, "APP_WITH_PDF" */
		std::vector<std::string> systemLibs;/*!< Windows libraries, "winhttp.lib" */
		std::string folder;          /*!< the module folder on disk */
	};

	/*! \brief Everything the creator knows. */
	struct Catalog {
		std::map<std::string, Library> libraries;
		std::map<std::string, Module> modules;
		std::vector<std::string> errors; /*!< one line per problem while reading ("file: reason") */

		const Library* library(const std::string& id) const;
		const Module* module(const std::string& id) const;
		/*! \brief Checks references between entries (unknown requires/conflicts/libraries); appends to errors. */
		void validate();
	};

	/*! \brief Parses one library file's text; false (and reason) if it is not usable. */
	bool ParseLibrary(const std::string& json, const std::string& id, Library& out, std::string& reason);
	/*! \brief Parses one module.json text; false (and reason) if it is not usable. */
	bool ParseModule(const std::string& json, const std::string& id, Module& out, std::string& reason);

	/*! \brief Reads root/libraries/ *.json and root/modules/ * /module.json, then validate(). */
	Catalog LoadCatalog(const std::string& root);

	/*! \brief Writes root/libraries/<lib.id>.json cleanly; false (and reason) on failure. */
	bool SaveLibraryJson(const std::string& root, const Library& lib, std::string& reason);

	/*! \brief Writes root/modules/<mod.id>/module.json cleanly; false (and reason) on failure. */
	bool SaveModuleJson(const std::string& root, const Module& mod, std::string& reason);

}
