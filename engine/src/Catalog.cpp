/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#include "Catalog.h"
#include "Json.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace Engine {

	namespace {

		std::vector<std::string> readStringArray(const Json::Value& arr, const char* field, std::string& reason) {
			std::vector<std::string> out;
			if (arr.isNull()) return out;
			if (!arr.isArray()) { reason = std::string("'") + field + "' must be an array"; return out; }
			for (const auto& item : arr.a) {
				if (item.type != Json::Value::Type::String || item.s.empty()) {
					reason = std::string("'") + field + "' entries must be non-empty strings";
					return out;
				}
				out.push_back(item.s);
			}
			return out;
		}

		bool readFile(const fs::path& path, std::string& out, std::string& reason) {
			std::ifstream f(path, std::ios::binary);
			if (!f) { reason = "cannot open file"; return false; }
			std::ostringstream ss;
			ss << f.rdbuf();
			out = ss.str();
			return true;
		}

	} // namespace

	bool ParseProvideMode(const std::string& text, ProvideMode& out) {
		if (text == "envvar" || text == "envvar_existing") { out = ProvideMode::EnvVarExisting; return true; }
		if (text == "envvar_set") { out = ProvideMode::EnvVarSet; return true; }
		if (text == "binaries") { out = ProvideMode::Binaries; return true; }
		if (text == "sources") { out = ProvideMode::Sources; return true; }
		if (text == "submodule") { out = ProvideMode::Submodule; return true; }
		if (text == "vcpkg") { out = ProvideMode::Vcpkg; return true; }
		return false;
	}

	const char* ToString(ProvideMode mode) {
		switch (mode) {
		case ProvideMode::EnvVarExisting: return "envvar_existing";
		case ProvideMode::EnvVarSet:      return "envvar_set";
		case ProvideMode::Binaries:       return "binaries";
		case ProvideMode::Sources:        return "sources";
		case ProvideMode::Submodule:      return "submodule";
		case ProvideMode::Vcpkg:          return "vcpkg";
		}
		return "envvar_existing";
	}

	bool ParseLibrary(const std::string& json, const std::string& id, Library& out, std::string& reason) {
		Json::Value root;
		if (!Json::parse(json, root) || !root.isObject()) {
			reason = "invalid JSON object";
			return false;
		}
		Library lib;
		lib.id = root.has("id") ? root["id"].str() : id;
		if (lib.id.empty()) { reason = "missing 'id'"; return false; }
		lib.name = root["name"].str();
		if (lib.name.empty()) { reason = "missing 'name'"; return false; }
		lib.version = root["version"].str();
		lib.license = root["license"].str();
		lib.url = root["url"].str();
		lib.envVar = root["envVar"].str();
		lib.folder = root["folder"].str();
		lib.includeDir = root["includeDir"].str("include");
		lib.libDir = root["libDir"].str("lib");
		lib.defaultLink = root["defaultLink"].str("default");
		lib.buildType = root["buildType"].str();
		lib.cmakeArgs = root["cmakeArgs"].str();
		lib.x64Only = root.has("x64Only") ? root["x64Only"].boolean(false) : false;

		reason.clear();
		lib.libs = readStringArray(root["libs"], "libs", reason);
		if (!reason.empty()) return false;
		lib.dlls = readStringArray(root["dlls"], "dlls", reason);
		if (!reason.empty()) return false;
		lib.deps = readStringArray(root["requires"], "requires", reason);
		if (!reason.empty()) return false;
		lib.systemLibs = readStringArray(root["systemLibs"], "systemLibs", reason);
		if (!reason.empty()) return false;

		const auto modes = readStringArray(root["modes"], "modes", reason);
		if (!reason.empty()) return false;
		if (modes.empty()) {
			lib.modes.push_back(ProvideMode::EnvVarExisting);
			lib.modes.push_back(ProvideMode::EnvVarSet);
		}
		else {
			for (const auto& m : modes) {
				ProvideMode pm = ProvideMode::EnvVarExisting;
				if (!ParseProvideMode(m, pm)) {
					reason = "unknown mode '" + m + "'";
					return false;
				}
				lib.modes.push_back(pm);
				if (m == "envvar") lib.modes.push_back(ProvideMode::EnvVarSet);
			}
		}

		out = std::move(lib);
		return true;
	}

	bool ParseModule(const std::string& json, const std::string& id, Module& out, std::string& reason) {
		Json::Value root;
		if (!Json::parse(json, root) || !root.isObject()) {
			reason = "invalid JSON object";
			return false;
		}
		Module mod;
		mod.id = root.has("id") ? root["id"].str() : id;
		if (mod.id.empty()) { reason = "missing 'id'"; return false; }
		mod.name = root["name"].str();
		if (mod.name.empty()) { reason = "missing 'name'"; return false; }
		mod.category = root["category"].str("General");
		mod.description = root["description"].str();
		mod.group = root["group"].str();
		mod.selectedByDefault = root.has("default") ? root["default"].boolean(true) : true;
		mod.required = root.has("required") ? root["required"].boolean(false) : false;
		if (mod.required) mod.selectedByDefault = true;

		reason.clear();
		mod.deps = readStringArray(root["requires"], "requires", reason);
		if (!reason.empty()) return false;
		mod.conflicts = readStringArray(root["conflicts"], "conflicts", reason);
		if (!reason.empty()) return false;
		mod.libraries = readStringArray(root["libraries"], "libraries", reason);
		if (!reason.empty()) return false;
		mod.files = readStringArray(root["files"], "files", reason);
		if (!reason.empty()) return false;
		mod.defines = readStringArray(root["defines"], "defines", reason);
		if (!reason.empty()) return false;
		mod.systemLibs = readStringArray(root["systemLibs"], "systemLibs", reason);
		if (!reason.empty()) return false;

		out = std::move(mod);
		return true;
	}

	const Library* Catalog::library(const std::string& id) const {
		const auto it = libraries.find(id);
		return it == libraries.end() ? nullptr : &it->second;
	}

	const Module* Catalog::module(const std::string& id) const {
		const auto it = modules.find(id);
		return it == modules.end() ? nullptr : &it->second;
	}

	void Catalog::validate() {
		for (const auto& [id, lib] : libraries) {
			for (const auto& req : lib.deps) {
				if (!library(req))
					errors.push_back("library '" + id + "': unknown required library '" + req + "'");
			}
		}
		for (const auto& [id, mod] : modules) {
			for (const auto& req : mod.deps) {
				if (!module(req))
					errors.push_back("module '" + id + "': unknown required module '" + req + "'");
			}
			for (const auto& conf : mod.conflicts) {
				if (!module(conf))
					errors.push_back("module '" + id + "': unknown conflicting module '" + conf + "'");
			}
			for (const auto& libId : mod.libraries) {
				if (!library(libId))
					errors.push_back("module '" + id + "': unknown library '" + libId + "'");
			}
		}
	}

	Catalog LoadCatalog(const std::string& root) {
		Catalog cat;
		const fs::path rootPath(root);

		std::error_code ec;
		const fs::path libsDir = rootPath / "libraries";
		if (fs::is_directory(libsDir, ec)) {
			std::vector<fs::path> entries;
			for (const auto& e : fs::directory_iterator(libsDir, ec)) {
				if (e.is_regular_file() && e.path().extension() == ".json")
					entries.push_back(e.path());
			}
			std::sort(entries.begin(), entries.end());
			for (const auto& p : entries) {
				const std::string id = p.stem().string();
				std::string text, reason;
				if (!readFile(p, text, reason)) {
					cat.errors.push_back(p.string() + ": " + reason);
					continue;
				}
				Library lib;
				if (!ParseLibrary(text, id, lib, reason)) {
					cat.errors.push_back(p.string() + ": " + reason);
					continue;
				}
				lib.sourceFile = p.string();
				if (cat.libraries.count(lib.id)) {
					cat.errors.push_back(p.string() + ": duplicate library id '" + lib.id + "'");
					continue;
				}
				cat.libraries.emplace(lib.id, std::move(lib));
			}
		}

		const fs::path modsDir = rootPath / "modules";
		if (fs::is_directory(modsDir, ec)) {
			std::vector<fs::path> dirs;
			for (const auto& e : fs::directory_iterator(modsDir, ec)) {
				if (e.is_directory()) dirs.push_back(e.path());
			}
			std::sort(dirs.begin(), dirs.end());
			for (const auto& d : dirs) {
				const fs::path manifest = d / "module.json";
				if (!fs::is_regular_file(manifest, ec)) continue;
				const std::string id = d.filename().string();
				std::string text, reason;
				if (!readFile(manifest, text, reason)) {
					cat.errors.push_back(manifest.string() + ": " + reason);
					continue;
				}
				Module mod;
				if (!ParseModule(text, id, mod, reason)) {
					cat.errors.push_back(manifest.string() + ": " + reason);
					continue;
				}
				mod.folder = d.string();
				if (cat.modules.count(mod.id)) {
					cat.errors.push_back(manifest.string() + ": duplicate module id '" + mod.id + "'");
					continue;
				}
				cat.modules.emplace(mod.id, std::move(mod));
			}
		}

		cat.validate();
		return cat;
	}

	namespace {
		std::string jsonEscape(const std::string& s) {
			std::string out;
			out.reserve(s.size() + 4);
			for (char c : s) {
				switch (c) {
				case '\\': out += "\\\\"; break;
				case '"':  out += "\\\""; break;
				case '\n': out += "\\n"; break;
				case '\r': out += "\\r"; break;
				case '\t': out += "\\t"; break;
				default:   out += c; break;
				}
			}
			return out;
		}

		void writeJsonArray(std::ostringstream& ss, const char* key, const std::vector<std::string>& arr, bool& first) {
			if (arr.empty()) return;
			if (!first) ss << ",\n";
			first = false;
			ss << "  \"" << key << "\": [";
			for (size_t i = 0; i < arr.size(); ++i) {
				if (i > 0) ss << ", ";
				ss << "\"" << jsonEscape(arr[i]) << "\"";
			}
			ss << "]";
		}

		void writeJsonStr(std::ostringstream& ss, const char* key, const std::string& val, bool& first) {
			if (val.empty()) return;
			if (!first) ss << ",\n";
			first = false;
			ss << "  \"" << key << "\": \"" << jsonEscape(val) << "\"";
		}
	} // namespace

	bool SaveLibraryJson(const std::string& root, const Library& lib, std::string& reason) {
		if (lib.id.empty()) { reason = "Library id cannot be empty"; return false; }
		if (lib.name.empty()) { reason = "Library name cannot be empty"; return false; }
		std::error_code ec;
		const fs::path dir = fs::path(root) / "libraries";
		fs::create_directories(dir, ec);
		if (ec) { reason = "Cannot create libraries directory: " + ec.message(); return false; }

		std::ostringstream ss;
		ss << "{\n";
		bool first = true;
		writeJsonStr(ss, "id", lib.id, first);
		writeJsonStr(ss, "name", lib.name, first);
		writeJsonStr(ss, "version", lib.version, first);
		writeJsonStr(ss, "license", lib.license, first);
		writeJsonStr(ss, "url", lib.url, first);
		writeJsonStr(ss, "envVar", lib.envVar, first);
		writeJsonStr(ss, "folder", lib.folder, first);
		writeJsonStr(ss, "includeDir", lib.includeDir.empty() ? "include" : lib.includeDir, first);
		writeJsonStr(ss, "libDir", lib.libDir.empty() ? "lib" : lib.libDir, first);
		if (!lib.defaultLink.empty() && lib.defaultLink != "default") {
			writeJsonStr(ss, "defaultLink", lib.defaultLink, first);
		}
		writeJsonStr(ss, "buildType", lib.buildType, first);
		writeJsonStr(ss, "cmakeArgs", lib.cmakeArgs, first);
		if (lib.x64Only) {
			if (!first) ss << ",\n";
			first = false;
			ss << "  \"x64Only\": true";
		}
		writeJsonArray(ss, "libs", lib.libs, first);
		writeJsonArray(ss, "dlls", lib.dlls, first);
		writeJsonArray(ss, "requires", lib.deps, first);
		writeJsonArray(ss, "systemLibs", lib.systemLibs, first);

		std::vector<std::string> modeStrs;
		for (ProvideMode m : lib.modes) {
			if (m == ProvideMode::EnvVarSet) continue; // implied by "envvar"
			modeStrs.push_back(m == ProvideMode::EnvVarExisting ? "envvar" : ToString(m));
		}
		writeJsonArray(ss, "modes", modeStrs, first);
		ss << "\n}\n";

		const fs::path outPath = dir / (lib.id + ".json");
		std::ofstream f(outPath, std::ios::binary | std::ios::trunc);
		if (!f) { reason = "Cannot write " + outPath.string(); return false; }
		f << ss.str();
		if (!f) { reason = "Write failed for " + outPath.string(); return false; }
		return true;
	}

	bool SaveModuleJson(const std::string& root, const Module& mod, std::string& reason) {
		if (mod.id.empty()) { reason = "Module id cannot be empty"; return false; }
		if (mod.name.empty()) { reason = "Module name cannot be empty"; return false; }
		std::error_code ec;
		const fs::path dir = fs::path(root) / "modules" / mod.id;
		fs::create_directories(dir, ec);
		if (ec) { reason = "Cannot create module directory: " + ec.message(); return false; }

		std::ostringstream ss;
		ss << "{\n";
		bool first = true;
		writeJsonStr(ss, "id", mod.id, first);
		writeJsonStr(ss, "name", mod.name, first);
		writeJsonStr(ss, "category", mod.category.empty() ? "Third-Party" : mod.category, first);
		writeJsonStr(ss, "description", mod.description, first);
		if (!first) ss << ",\n";
		ss << "  \"selectedByDefault\": " << (mod.selectedByDefault ? "true" : "false");
		first = false;
		writeJsonArray(ss, "libraries", mod.libraries, first);
		writeJsonArray(ss, "defines", mod.defines, first);
		writeJsonArray(ss, "systemLibs", mod.systemLibs, first);
		ss << "\n}\n";

		const fs::path outPath = dir / "module.json";
		std::ofstream f(outPath, std::ios::binary | std::ios::trunc);
		if (!f) { reason = "Cannot write " + outPath.string(); return false; }
		f << ss.str();
		if (!f) { reason = "Write failed for " + outPath.string(); return false; }
		return true;
	}

}
