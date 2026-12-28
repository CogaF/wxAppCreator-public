/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#include "ProjectConfigJson.h"
#include "Json.h"

#include <fstream>
#include <sstream>

namespace Engine {

	namespace {

		void readStrings(const Json::Value& arr, std::vector<std::string>& out) {
			if (!arr.isArray()) return;
			out.clear();
			for (const auto& item : arr.a) {
				if (item.type == Json::Value::Type::String && !item.s.empty())
					out.push_back(item.s);
			}
		}

		void writeStrings(Json::Writer& w, const char* key, const std::vector<std::string>& list) {
			w.key(key).beginArray();
			for (const auto& s : list) w.str(s);
			w.endArray();
		}

	} // namespace

	bool ParseProjectConfig(const std::string& json, ProjectConfig& cfg, std::string& reason) {
		Json::Value root;
		if (!Json::parse(json, root) || !root.isObject()) {
			reason = "invalid JSON object";
			return false;
		}
		auto getStr = [&](const char* k, std::string& dst) {
			if (root.has(k) && root[k].type == Json::Value::Type::String) dst = root[k].s;
		};
		auto getStrNonEmpty = [&](const char* k, std::string& dst) {
			if (root.has(k) && root[k].type == Json::Value::Type::String && !root[k].s.empty())
				dst = root[k].s;
		};
		getStr("appName", cfg.appName);
		getStr("identifier", cfg.identifier);
		getStr("destination", cfg.destination);
		getStr("libsRoot", cfg.libsRoot);
		getStr("prebuildsRoot", cfg.prebuildsRoot);
		getStr("holder", cfg.holder);
		getStr("author", cfg.author);
		getStr("contact", cfg.contact);
		getStr("description", cfg.description);
		getStr("website", cfg.website);
		getStr("issues", cfg.issues);
		getStr("developerPage", cfg.developerPage);
		getStrNonEmpty("year", cfg.year);
		getStrNonEmpty("licenseSpdx", cfg.licenseSpdx);
		getStr("iconTop", cfg.iconTop);
		getStr("iconBottom", cfg.iconBottom);
		getStrNonEmpty("theme", cfg.theme);
		getStrNonEmpty("accentHex", cfg.accentHex);
		getStrNonEmpty("installerEnvVar", cfg.installerEnvVar);
		getStrNonEmpty("installerKitFolder", cfg.installerKitFolder);
		getStrNonEmpty("branch", cfg.branch);

		if (root.has("includeInstaller")) cfg.includeInstaller = root["includeInstaller"].boolean(cfg.includeInstaller);
		if (root.has("includeDemoProject")) cfg.includeDemoProject = root["includeDemoProject"].boolean(cfg.includeDemoProject);
		if (root.has("dryRun")) cfg.dryRun = root["dryRun"].boolean(cfg.dryRun);

		readStrings(root["targetOS"], cfg.targetOS);
		readStrings(root["ides"], cfg.ides);
		readStrings(root["modules"], cfg.modules);
		readStrings(root["languages"], cfg.languages);
		readStrings(root["extraGitignore"], cfg.extraGitignore);

		if (root.has("builds") && root["builds"].isArray()) {
			cfg.builds.clear();
			for (const auto& b : root["builds"].a) {
				if (b.isObject()) {
					BuildTarget bt;
					bt.config = b["config"].str("Release");
					bt.platform = b["platform"].str("x64");
					cfg.builds.push_back(bt);
				}
				else if (b.type == Json::Value::Type::String) {
					const size_t bar = b.s.find('|');
					if (bar != std::string::npos) {
						cfg.builds.push_back({ b.s.substr(0, bar), b.s.substr(bar + 1) });
					}
				}
			}
		}

		if (root.has("deps") && root["deps"].isObject()) {
			cfg.deps.clear();
			for (const auto& [libId, val] : root["deps"].o) {
				if (!val.isObject()) continue;
				DepSetting ds;
				if (val.has("mode")) ParseProvideMode(val["mode"].str("envvar_existing"), ds.mode);
				ds.envVar = val["envVar"].str();
				ds.machineScope = val["machineScope"].boolean(false);
				ds.folder = val["folder"].str();
				ds.sharedRoot = val["sharedRoot"].str();
				ds.linkMode = val["linkMode"].str();
				ds.sourcePath = val["sourcePath"].str();
				cfg.deps[libId] = ds;
			}
		}

		reason.clear();
		return true;
	}

	bool LoadProjectConfigFile(const std::string& path, ProjectConfig& cfg, std::string& reason) {
		std::ifstream f(path, std::ios::binary);
		if (!f) { reason = "cannot open '" + path + "'"; return false; }
		std::ostringstream ss;
		ss << f.rdbuf();
		return ParseProjectConfig(ss.str(), cfg, reason);
	}

	std::string SerializeProjectConfig(const ProjectConfig& cfg) {
		Json::Writer w;
		w.beginObject();
		w.key("appName").str(cfg.appName);
		w.key("identifier").str(cfg.identifier);
		w.key("destination").str(cfg.destination);
		w.key("libsRoot").str(cfg.libsRoot);
		w.key("prebuildsRoot").str(cfg.prebuildsRoot);
		w.key("holder").str(cfg.holder);
		w.key("author").str(cfg.author);
		w.key("contact").str(cfg.contact);
		w.key("description").str(cfg.description);
		w.key("website").str(cfg.website);
		w.key("issues").str(cfg.issues);
		w.key("developerPage").str(cfg.developerPage);
		w.key("year").str(cfg.year);
		w.key("licenseSpdx").str(cfg.licenseSpdx);
		w.key("iconTop").str(cfg.iconTop);
		w.key("iconBottom").str(cfg.iconBottom);
		w.key("theme").str(cfg.theme);
		w.key("accentHex").str(cfg.accentHex);
		w.key("includeInstaller").boolean(cfg.includeInstaller);
		w.key("includeDemoProject").boolean(cfg.includeDemoProject);
		w.key("installerEnvVar").str(cfg.installerEnvVar);
		w.key("installerKitFolder").str(cfg.installerKitFolder);
		w.key("branch").str(cfg.branch);

		w.key("builds").beginArray();
		for (const auto& bt : cfg.builds) w.str(bt.config + "|" + bt.platform);
		w.endArray();

		writeStrings(w, "targetOS", cfg.targetOS);
		writeStrings(w, "ides", cfg.ides);
		writeStrings(w, "modules", cfg.modules);
		writeStrings(w, "languages", cfg.languages);
		writeStrings(w, "extraGitignore", cfg.extraGitignore);

		w.key("deps").beginObject();
		for (const auto& [libId, ds] : cfg.deps) {
			w.key(libId).beginObject();
			w.key("mode").str(ToString(ds.mode));
			w.key("envVar").str(ds.envVar);
			w.key("machineScope").boolean(ds.machineScope);
			w.key("folder").str(ds.folder);
			w.key("sharedRoot").str(ds.sharedRoot);
			w.key("linkMode").str(ds.linkMode);
			w.key("sourcePath").str(ds.sourcePath);
			w.endObject();
		}
		w.endObject();

		w.endObject();
		return w.text() + "\n";
	}

	bool SaveProjectConfigFile(const std::string& path, const ProjectConfig& cfg, std::string& reason) {
		std::ofstream f(path, std::ios::binary);
		if (!f) { reason = "cannot write '" + path + "'"; return false; }
		const std::string s = SerializeProjectConfig(cfg);
		f.write(s.data(), static_cast<std::streamsize>(s.size()));
		if (!f) { reason = "write error on '" + path + "'"; return false; }
		reason.clear();
		return true;
	}

}
