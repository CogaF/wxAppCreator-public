/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#include "Catalog.h"
#include "Generator.h"
#include "Licenses.h"
#include "ProjectConfigJson.h"
#include "Resolver.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace {

	int gFailed = 0;

	void check(bool cond, const char* expr, int line) {
		if (!cond) {
			std::cerr << "FAIL line " << line << ": " << expr << "\n";
			++gFailed;
		}
	}

#define CHECK(c) check((c), #c, __LINE__)

	bool contains(const std::vector<std::string>& v, const std::string& x) {
		return std::find(v.begin(), v.end(), x) != v.end();
	}

	size_t indexOf(const std::vector<std::string>& v, const std::string& x) {
		return static_cast<size_t>(std::find(v.begin(), v.end(), x) - v.begin());
	}

	void testLibraryParsing() {
		Engine::Library lib;
		std::string reason;
		CHECK(Engine::ParseLibrary(
			R"({"name":"Foo","version":"1.0","license":"MIT","envVar":"VC_FOO","libs":["foo.lib"],"modes":["binaries","envvar"]})",
			"foo", lib, reason));
		CHECK(lib.id == "foo");
		CHECK(lib.modes.size() == 3 && lib.modes[0] == Engine::ProvideMode::Binaries
			&& lib.modes[1] == Engine::ProvideMode::EnvVarExisting
			&& lib.modes[2] == Engine::ProvideMode::EnvVarSet);

		CHECK(!Engine::ParseLibrary("{bad", "foo", lib, reason));
		CHECK(!Engine::ParseLibrary(R"({"name":"Foo","modes":["nope"]})", "foo", lib, reason));
	}

	void testLicenses() {
		// wxWidgets has the WxWindows-exception: fine even for static proprietary apps.
		auto wx = Engine::CheckLicense("LicenseRef-Proprietary", "wxwidgets",
			"LGPL-2.0-or-later WITH WxWindows-exception-3.1", true);
		CHECK(wx.empty());

		// Plain LGPL static in a proprietary app -> warning.
		auto podofo = Engine::CheckLicense("LicenseRef-Proprietary", "podofo", "LGPL-2.0-or-later", true);
		CHECK(podofo.size() == 1 && podofo[0].level == Engine::LicenseIssue::Level::Warning);

		// GPL in MIT app -> error.
		auto gpl = Engine::CheckLicense("MIT", "gpllib", "GPL-3.0-or-later", false);
		CHECK(gpl.size() == 1 && gpl[0].level == Engine::LicenseIssue::Level::Error);
	}

	void testResolver() {
		Engine::Catalog cat;
		std::string r;
		Engine::Library l;
		CHECK(Engine::ParseLibrary(R"({"name":"z","license":"Zlib"})", "zlib", l, r));
		cat.libraries["zlib"] = l;
		CHECK(Engine::ParseLibrary(R"({"name":"p","license":"LGPL-2.0-or-later","requires":["zlib"]})", "podofo", l, r));
		cat.libraries["podofo"] = l;

		Engine::Module m;
		CHECK(Engine::ParseModule(R"({"name":"Core","required":true})", "core", m, r));
		cat.modules["core"] = m;
		CHECK(Engine::ParseModule(R"({"name":"SQLite plain","group":"db","default":false})", "db_plain", m, r));
		cat.modules["db_plain"] = m;
		CHECK(Engine::ParseModule(R"({"name":"SQLite3MC","group":"db","default":true})", "db_3mc", m, r));
		cat.modules["db_3mc"] = m;
		CHECK(Engine::ParseModule(R"({"name":"PDF","requires":["core"],"libraries":["podofo"],"defines":["APP_WITH_PDF"],"systemLibs":["gdi32.lib"]})", "pdf", m, r));
		cat.modules["pdf"] = m;
		cat.validate();
		CHECK(cat.errors.empty());

		// Requesting only pdf pulls in core and transitive library zlib before podofo.
		Engine::ResolveRequest req;
		req.modules = { "pdf" };
		auto res = Engine::Resolve(cat, req);
		CHECK(res.ok());
		CHECK(contains(res.added, "core"));
		CHECK(indexOf(res.modules, "core") < indexOf(res.modules, "pdf"));
		CHECK(indexOf(res.libraries, "zlib") < indexOf(res.libraries, "podofo"));
		CHECK(res.defines.count("APP_WITH_PDF") == 1);
		CHECK(res.systemLibs.count("gdi32.lib") == 1);

		// Exclusive group conflict.
		req.modules = { "db_plain", "db_3mc" };
		auto bad = Engine::Resolve(cat, req);
		CHECK(!bad.ok());
	}

	void testRepoCatalog(const std::string& repoRoot) {
		auto cat = Engine::LoadCatalog(repoRoot);
		for (const auto& e : cat.errors) std::cerr << "Catalog error: " << e << "\n";
		CHECK(cat.errors.empty());
		CHECK(cat.library("wxwidgets") != nullptr);
		CHECK(cat.library("podofo") != nullptr);
	}

	std::string readText(const std::filesystem::path& p) {
		std::ifstream f(p, std::ios::binary);
		std::ostringstream ss;
		ss << f.rdbuf();
		return ss.str();
	}

	void testGenerator(const std::string& repoRoot) {
		auto cat = Engine::LoadCatalog(repoRoot);
		const std::filesystem::path tmp = std::filesystem::temp_directory_path() / "wxappcreator_test_gen";
		std::error_code ec;
		std::filesystem::remove_all(tmp, ec);

		Engine::ProjectConfig cfg;
		cfg.appName = "Sample Device";
		cfg.identifier = "SampleDevice";
		cfg.destination = tmp.string();
		cfg.builds = { { "Release", "x64" } };
		cfg.holder = "Fation Coga";
		cfg.author = "Fation Coga";
		cfg.description = "Test generated app";
		cfg.languages = { "en", "it", "de" };
		cfg.deps["wxwidgets"] = { Engine::ProvideMode::EnvVarSet, "WXWIN_CUSTOM", true, "", "", "", "" };
		cfg.dryRun = true;

		auto dry = Engine::Generate(cat, repoRoot, cfg);
		CHECK(dry.ok);
		CHECK(!dry.files.empty());
		CHECK(!std::filesystem::exists(tmp));
		CHECK(!dry.warnings.empty()); // machine-scope admin warning

		cfg.dryRun = false;
		auto rep = Engine::Generate(cat, repoRoot, cfg);
		CHECK(rep.ok);
		CHECK(std::filesystem::is_regular_file(tmp / "SampleDevice.sln"));
		CHECK(std::filesystem::is_regular_file(tmp / "SampleDevice.vcxproj"));
		CHECK(std::filesystem::is_regular_file(tmp / "Directory.Build.props"));
		CHECK(std::filesystem::is_regular_file(tmp / "Directory.Build.targets"));
		CHECK(std::filesystem::is_regular_file(tmp / "THIRD-PARTY-NOTICES.md"));
		CHECK(std::filesystem::is_regular_file(tmp / "wxappcreator.lock"));
		CHECK(std::filesystem::is_regular_file(tmp / "tools" / "setup-env.ps1"));
		CHECK(std::filesystem::is_regular_file(tmp / "languages" / "language-de.xml"));
		CHECK(readText(tmp / "tools" / "setup-env.ps1").find("'Machine'") != std::string::npos);

		const std::string sln = readText(tmp / "SampleDevice.sln");
		CHECK(sln.find("Release|x64") != std::string::npos);
		CHECK(sln.find("Debug|Win32") == std::string::npos);

		const std::string vcx = readText(tmp / "SampleDevice.vcxproj");
		CHECK(vcx.find("Release|x64") != std::string::npos);
		CHECK(vcx.find("Debug_DLL|Win32") == std::string::npos);

		const std::string appInfo = readText(tmp / "include" / "AppInfo.h");
		CHECK(appInfo.find("kName = \"Sample Device\"") != std::string::npos);
		CHECK(appInfo.find("Test generated app") != std::string::npos);

		const std::string lic = readText(tmp / "LICENSE.md");
		CHECK(lic.find("All rights reserved") != std::string::npos);

		auto up = Engine::UpgradeProject(cat, repoRoot, tmp.string(), false);
		CHECK(up.ok);
		CHECK(!up.files.empty());

		// Multi-OS + Multi-IDE layout test: projects/<win|lin|mac>/<vs|vscode|codeblocks|cmake>/
		const std::filesystem::path tmpMulti = std::filesystem::temp_directory_path() / "wxappcreator_test_multi";
		std::filesystem::remove_all(tmpMulti, ec);
		cfg.destination = tmpMulti.string();
		cfg.targetOS = { "windows", "linux", "macos" };
		cfg.ides = { "vs", "vscode", "codeblocks", "cmake" };
		auto multi = Engine::Generate(cat, repoRoot, cfg);
		CHECK(multi.ok);
		CHECK(std::filesystem::is_regular_file(tmpMulti / "projects" / "win" / "vs" / "SampleDevice.sln"));
		CHECK(std::filesystem::is_regular_file(tmpMulti / "projects" / "win" / "vs" / "SampleDevice.vcxproj"));
		CHECK(std::filesystem::is_regular_file(tmpMulti / "projects" / "win" / "vs" / "libsDemo.vcxproj"));
		CHECK(std::filesystem::is_regular_file(tmpMulti / "projects" / "win" / "vs" / "Directory.Build.props"));
		CHECK(std::filesystem::is_regular_file(tmpMulti / "projects" / "win" / "vs" / "Directory.Build.targets"));
		CHECK(std::filesystem::is_regular_file(tmpMulti / "src_demo" / "LibsDemoApp.cpp"));
		CHECK(std::filesystem::is_regular_file(tmpMulti / "src_demo" / "ModuleDemos.h"));
		CHECK(readText(tmpMulti / "projects" / "win" / "vs" / "SampleDevice.sln").find("libsDemo") != std::string::npos);
		CHECK(readText(tmpMulti / "projects" / "win" / "vs" / "Directory.Build.props").find("StrictDependencies") != std::string::npos);
		CHECK(readText(tmpMulti / "projects" / "win" / "vs" / "Directory.Build.targets").find("CheckResolvedDependencies") != std::string::npos);
		CHECK(std::filesystem::is_regular_file(tmpMulti / "projects" / "win" / "codeblocks" / "SampleDevice.cbp"));
		CHECK(std::filesystem::is_regular_file(tmpMulti / "projects" / "lin" / "codeblocks" / "SampleDevice.cbp"));
		CHECK(std::filesystem::is_regular_file(tmpMulti / "projects" / "mac" / "codeblocks" / "SampleDevice.cbp"));
		CHECK(std::filesystem::is_regular_file(tmpMulti / "projects" / "win" / "vscode" / "SampleDevice.code-workspace"));
		CHECK(std::filesystem::is_regular_file(tmpMulti / "projects" / "lin" / "vscode" / "SampleDevice.code-workspace"));
		CHECK(std::filesystem::is_regular_file(tmpMulti / "projects" / "mac" / "vscode" / "SampleDevice.code-workspace"));
		CHECK(std::filesystem::is_regular_file(tmpMulti / "projects" / "win" / "cmake" / "CMakeLists.txt"));
		CHECK(std::filesystem::is_regular_file(tmpMulti / "projects" / "lin" / "cmake" / "CMakeLists.txt"));
		CHECK(std::filesystem::is_regular_file(tmpMulti / "projects" / "mac" / "cmake" / "CMakeLists.txt"));
		CHECK(std::filesystem::is_regular_file(tmpMulti / "CMakeLists.txt"));
		CHECK(std::filesystem::is_regular_file(tmpMulti / "CMakePresets.json"));
		CHECK(std::filesystem::is_regular_file(tmpMulti / ".vscode" / "tasks.json"));
		CHECK(std::filesystem::is_regular_file(tmpMulti / "src" / "sources.txt"));
		CHECK(!std::filesystem::exists(tmpMulti / "SampleDevice.sln"));
		// PoDoFo defaults to dynamic (no static-LGPL warning); forcing static triggers non-commercialization warning.
		bool hasPodofoWarn = false;
		for (const auto& w : multi.warnings) {
			if (w.find("podofo") != std::string::npos) hasPodofoWarn = true;
		}
		CHECK(!hasPodofoWarn);

		cfg.deps["podofo"] = { Engine::ProvideMode::EnvVarExisting, "", false, "", "", "static", "" };
		cfg.dryRun = true;
		auto staticRep = Engine::Generate(cat, repoRoot, cfg);
		bool hasCommercialWarn = false;
		for (const auto& w : staticRep.warnings) {
			if (w.find("cannot be commercialized") != std::string::npos) hasCommercialWarn = true;
		}
		CHECK(hasCommercialWarn);
		std::filesystem::remove_all(tmpMulti, ec);

		// Verify wxgraph Directory.Build.targets uses dynamic $(DepConfig)\$(ArchShort)\$(WxGraphKind) and never hardcoded Release/x64/static.
		const auto tmpWg = std::filesystem::temp_directory_path() / "wxappcreator_test_wxgraph";
		std::filesystem::remove_all(tmpWg, ec);
		Engine::ProjectConfig wgCfg;
		wgCfg.appName = "Wg App";
		wgCfg.identifier = "WgApp";
		wgCfg.destination = tmpWg.string();
		wgCfg.modules = { "wxgraph" };
		wgCfg.targetOS = { "windows" };
		wgCfg.ides = { "vs" };
		auto wgRep = Engine::Generate(cat, repoRoot, wgCfg);
		CHECK(wgRep.ok);
		{
			const auto targetsPath = std::filesystem::exists(tmpWg / "projects" / "win" / "vs" / "Directory.Build.targets")
				? (tmpWg / "projects" / "win" / "vs" / "Directory.Build.targets")
				: (tmpWg / "Directory.Build.targets");
			CHECK(std::filesystem::is_regular_file(targetsPath));
			std::ifstream tf(targetsPath);
			std::ostringstream tbuf;
			tbuf << tf.rdbuf();
			const std::string tstr = tbuf.str();
			CHECK(tstr.find("$(DepRoot_wxgraph)\\$(DepConfig)\\$(ArchShort)\\$(WxGraphKind)") != std::string::npos);
			CHECK(tstr.find("Release/x64/static") == std::string::npos);
			CHECK(tstr.find("Release\\x64\\static") == std::string::npos);
			CHECK(std::filesystem::is_regular_file(tmpWg / "include" / "LiveTrendShowcasePanel.h"));
			CHECK(readText(tmpWg / "include" / "ModuleShowcaseTabs.h").find("LiveTrendShowcasePanel") != std::string::npos);
		}
		std::filesystem::remove_all(tmpWg, ec);

		// Verify JoltPhysics ABI defines, OpenSSL DLL preservation, and gRPC DLL bridge isolation.
		{
			const auto tmpLink = std::filesystem::temp_directory_path() / "wxappcreator_test_jolt_grpc";
			std::filesystem::remove_all(tmpLink, ec);
			Engine::ProjectConfig linkCfg;
			linkCfg.appName = "Jolt Grpc App";
			linkCfg.identifier = "JoltGrpcApp";
			linkCfg.destination = tmpLink.string();
			linkCfg.targetOS = { "windows" };
			linkCfg.ides = { "vs" };
			linkCfg.modules = { "jolt", "grpc", "openssl", "protobuf", "abseil" };
			auto linkRep = Engine::Generate(cat, repoRoot, linkCfg);
			CHECK(linkRep.ok);
			const auto targetsPath = std::filesystem::exists(tmpLink / "projects" / "win" / "vs" / "Directory.Build.targets")
				? (tmpLink / "projects" / "win" / "vs" / "Directory.Build.targets")
				: (tmpLink / "Directory.Build.targets");
			CHECK(std::filesystem::is_regular_file(targetsPath));
			const std::string tstr = readText(targetsPath);
			CHECK(tstr.find("JPH_DEBUG_RENDERER;JPH_PROFILE_ENABLED;JPH_OBJECT_STREAM;JPH_FLOATING_POINT_EXCEPTIONS_ENABLED;") != std::string::npos);
			CHECK(tstr.find("Condition=\"'$(Platform)'=='x64'\">JPH_DEBUG_RENDERER;") != std::string::npos);
			CHECK(tstr.find("Condition=\"'$(Platform)'=='x64' And '$(DepConfig)'=='Debug'\">JPH_ENABLE_ASSERTS;") != std::string::npos);
			CHECK(tstr.find("Condition=\"'$(Platform)'=='x64' And '$(LinkKind)'=='dll'\">JPH_SHARED_LIBRARY;") != std::string::npos);
			CHECK(tstr.find("Condition=\"'$(Platform)'=='x64' And '$(LinkKind)'=='dll'\">ABSL_CONSUME_DLL;") != std::string::npos);
			CHECK(tstr.find("Condition=\"'$(LinkKind)'=='dll'\">PROTOBUF_USE_DLLS;") != std::string::npos);
			CHECK(tstr.find("Condition=\"'$(Platform)'=='x64'\">APP_WITH_ABSEIL;APP_WITH_GRPC;APP_WITH_JOLT;APP_USE_GRPC_BRIDGE=1;") != std::string::npos);
			CHECK(tstr.find("<PreprocessorDefinitions>WIN32_LEAN_AND_MEAN;APP_WITH_OPENSSL;APP_WITH_PROTOBUF;") != std::string::npos);
			CHECK(tstr.find("<AdditionalIncludeDirectories Condition=\"'$(Platform)'=='x64'\">$(DepRoot_abseil)\\include;$(DepRoot_abseil);$(DepRoot_jolt)\\include;$(DepRoot_jolt);%(AdditionalIncludeDirectories)</AdditionalIncludeDirectories>") != std::string::npos);
			CHECK(tstr.find("/FORCE:MULTIPLE") == std::string::npos);
			CHECK(tstr.find("$(_WildLibs_grpc)") == std::string::npos);
			CHECK(tstr.find("Name=\"BuildGrpcBridge\"") != std::string::npos);
			CHECK(tstr.find("$(Platform)'=='x64' And Exists('$(DepRoot_grpc)')") != std::string::npos);
			CHECK(tstr.find("Note: skipping x64-only library 'gRPC C++' (grpc) on $(Platform) build.") != std::string::npos);
			CHECK(cat.library("grpc") && cat.library("grpc")->x64Only);
			CHECK(cat.library("protobuf") && !cat.library("protobuf")->x64Only);
			CHECK(tstr.find("$(OutDir)libcrypto-3-x64.dll") == std::string::npos);
			CHECK(tstr.find("$(DepRoot_openssl)\\$(ArchShort)\\include;") != std::string::npos);
			CHECK(tstr.find("$(DepRoot_openssl)\\$(ArchShort)\\lib;") != std::string::npos);
			CHECK(tstr.find("<Exec Command=\"if exist &quot;$(DepRoot_openssl)\\$(ArchShort)\\$(DepConfig)\\dll\\*.dll&quot;") != std::string::npos);
			CHECK(tstr.find("$(DepRoot_openssl)\\$(ArchShort)\\lib\\ossl-modules\\*.dll") != std::string::npos);
			const auto bridgeVcx = targetsPath.parent_path() / "GrpcBridge.vcxproj";
			CHECK(std::filesystem::is_regular_file(bridgeVcx));
			CHECK(std::filesystem::is_regular_file(tmpLink / "src_grpc" / "GrpcBridge.cpp"));
			const std::string bstr = readText(bridgeVcx);
			CHECK(bstr.find("<ImportThirdPartyDeps>false</ImportThirdPartyDeps>") != std::string::npos);
			CHECK(bstr.find("$(_GrpcBridgeLibs)") != std::string::npos);
			CHECK(bstr.find("Name=\"CheckGrpcBridgeDependencies\"") != std::string::npos);
			CHECK(bstr.find("'$(_GrpcBridgeLibs)'==''") != std::string::npos);
			CHECK(tstr.find("DependsOnTargets=\"CheckResolvedDependencies\"") != std::string::npos);
			CHECK(tstr.find("DepRoot_fmt") == std::string::npos);
			CHECK(tstr.find("fmt.lib") == std::string::npos);
			CHECK(tstr.find("APP_WITH_FMT") == std::string::npos);
			std::filesystem::remove_all(tmpLink, ec);
		}

		// Verify fmt is unchecked by default and not pulled in when unchecked (even with spdlog + openxlsx).
		{
			const auto defMods = Engine::DefaultSelection(cat);
			CHECK(std::find(defMods.begin(), defMods.end(), "fmt") == defMods.end());

			const auto tmpNoFmt = std::filesystem::temp_directory_path() / "wxappcreator_test_no_fmt";
			std::filesystem::remove_all(tmpNoFmt, ec);
			Engine::ProjectConfig noFmtCfg;
			noFmtCfg.appName = "No Fmt App";
			noFmtCfg.identifier = "NoFmtApp";
			noFmtCfg.destination = tmpNoFmt.string();
			noFmtCfg.targetOS = { "windows" };
			noFmtCfg.ides = { "vs" };
			noFmtCfg.modules = { "spdlog", "openxlsx" };
			auto noFmtRep = Engine::Generate(cat, repoRoot, noFmtCfg);
			CHECK(noFmtRep.ok);
			CHECK(std::find(noFmtRep.resolution.libraries.begin(), noFmtRep.resolution.libraries.end(), "fmt") == noFmtRep.resolution.libraries.end());
			const auto vsDir = std::filesystem::exists(tmpNoFmt / "projects" / "win" / "vs")
				? (tmpNoFmt / "projects" / "win" / "vs")
				: tmpNoFmt;
			const std::string pstr = readText(vsDir / "Directory.Build.props");
			const std::string tstr2 = readText(vsDir / "Directory.Build.targets");
			CHECK(pstr.find("DepRoot_fmt") == std::string::npos);
			CHECK(pstr.find("VC_FMT") == std::string::npos);
			CHECK(tstr2.find("DepRoot_fmt") == std::string::npos);
			CHECK(tstr2.find("fmt.lib") == std::string::npos);
			CHECK(tstr2.find("APP_WITH_FMT") == std::string::npos);
			CHECK(tstr2.find("SPDLOG_FMT_EXTERNAL") == std::string::npos);
			std::filesystem::remove_all(tmpNoFmt, ec);
		}

		std::filesystem::remove_all(tmp, ec);
	}

	void testProjectConfigJson(const std::string& repoRoot) {
		Engine::ProjectConfig orig;
		orig.appName = "Round Trip";
		orig.identifier = "RoundTrip";
		orig.destination = "/tmp/rt";
		orig.builds = { { "Debug", "x64" }, { "Release", "x64" } };
		orig.modules = { "core", "serial" };
		orig.deps["wxwidgets"] = { Engine::ProvideMode::Binaries, "WXWIN", true, "wx333", "", "", "K:\\libs\\wx" };

		const std::string json = Engine::SerializeProjectConfig(orig);
		Engine::ProjectConfig back;
		std::string reason;
		CHECK(Engine::ParseProjectConfig(json, back, reason));
		CHECK(back.appName == "Round Trip");
		CHECK(back.builds.size() == 2 && back.builds[1].config == "Release");
		CHECK(back.deps["wxwidgets"].mode == Engine::ProvideMode::Binaries);
		CHECK(back.deps["wxwidgets"].machineScope == true);

		// Verify empty installer/branch strings preserve sensible defaults
		const std::string userJson =
			R"({"appName":"My App","identifier":"MyApp","destination":"W:\\TestProject","holder":"Coga Fation","author":"Coga Fation","contact":"coga.fation@gmail.com","description":"My App description","website":"","issues":"","developerPage":"","year":"2026","licenseSpdx":"LicenseRef-Proprietary","iconTop":"My","iconBottom":"App","theme":"dark","accentHex":"#FF8040","includeInstaller":true,"installerEnvVar":"","installerKitFolder":"","branch":"","builds":["Debug|x64","Release|x64"],"targetOS":["linux","macos","windows"],"ides":["cmake","codeblocks","vs","vscode"],"modules":["boost","ed25519_license","sqlite3mc_db"],"languages":["de","en","fr","it"],"extraGitignore":[],"deps":{"podofo":{"mode":"binaries","envVar":"VC_PODOFO","machineScope":false,"folder":"podofo","sharedRoot":"","linkMode":"dynamic"}}})";
		Engine::ProjectConfig ucfg;
		CHECK(Engine::ParseProjectConfig(userJson, ucfg, reason));
		CHECK(ucfg.theme == "dark");
		CHECK(ucfg.accentHex == "#FF8040");
		CHECK(ucfg.installerEnvVar == "WXAPPTEMPLATE_KIT");
		CHECK(ucfg.installerKitFolder == "wxAppTemplateKit");
		CHECK(ucfg.branch == "main");
		CHECK(ucfg.languages.size() == 4);
		CHECK(ucfg.targetOS.size() == 3);
		CHECK(ucfg.ides.size() == 4);
		CHECK(ucfg.deps["podofo"].mode == Engine::ProvideMode::Binaries);
		CHECK(ucfg.deps["podofo"].linkMode == "dynamic");

		Engine::ProjectConfig preset;
		CHECK(Engine::LoadProjectConfigFile(repoRoot + "/presets/serial-tool.json", preset, reason));
		CHECK(preset.identifier == "SerialTool");
	}

	void testBundleDiscovery(const std::string& repoRoot) {
		auto cat = Engine::LoadCatalog(repoRoot);
		const std::filesystem::path bundle = std::filesystem::temp_directory_path() / "wxappcreator_test_bundle";
		std::error_code ec;
		std::filesystem::remove_all(bundle, ec);

		std::filesystem::create_directories(bundle / "wxWidgets-3.3.3" / "include", ec);
		std::filesystem::create_directories(bundle / "wxWidgets-3.3.3" / "lib" / "vc_x64_lib", ec);
		std::filesystem::create_directories(bundle / "boost" / "boost", ec);
		std::filesystem::create_directories(bundle / "SQLite3MC" / "include", ec);
		std::filesystem::create_directories(bundle / "SQLite3MC" / "x64" / "Release" / "lib", ec);
		std::filesystem::create_directories(bundle / "openssl" / "include", ec);
		std::filesystem::create_directories(bundle / "openssl" / "lib", ec);
		std::filesystem::create_directories(bundle / "wjwwood_serial" / "include", ec);
		std::filesystem::create_directories(bundle / "wjwwood_serial" / "x64" / "Release" / "lib", ec);
		std::filesystem::create_directories(bundle / "OpenXLSX" / "include", ec);
		std::filesystem::create_directories(bundle / "OpenXLSX" / "x64" / "Release" / "lib", ec);
		std::filesystem::create_directories(bundle / "libxls" / "include", ec);
		std::filesystem::create_directories(bundle / "libxls" / "x64" / "Release" / "lib", ec);
		std::filesystem::create_directories(bundle / "muparser" / "include", ec);
		std::filesystem::create_directories(bundle / "muparser" / "x64" / "Release" / "lib", ec);
		std::filesystem::create_directories(bundle / "exprtk" / "include", ec);
		std::filesystem::create_directories(bundle / "eigen" / "include" / "Eigen", ec);
		std::filesystem::create_directories(bundle / "bit7z" / "include" / "bit7z", ec);
		std::filesystem::create_directories(bundle / "bit7z" / "x64" / "Release" / "lib", ec);

		CHECK(cat.library("openxlsx") != nullptr);
		CHECK(cat.library("libxls") != nullptr);
		CHECK(cat.library("muparser") != nullptr);
		CHECK(cat.library("exprtk") != nullptr);
		CHECK(cat.library("eigen") != nullptr);
		CHECK(cat.library("bit7z") != nullptr);
		CHECK(cat.module("bit7z") != nullptr);

		Engine::ProjectConfig cfg;
		cfg.appName = "Bundle App";
		cfg.identifier = "BundleApp";
		const std::filesystem::path outDir = std::filesystem::temp_directory_path() / "wxappcreator_test_bundle_out";
		std::filesystem::remove_all(outDir, ec);
		cfg.destination = outDir.string();
		cfg.builds = { { "Release", "x64" } };
		cfg.modules = { "boost", "sqlite3mc_db", "serial_port", "openxlsx", "libxls", "muparser", "exprtk", "eigen", "bit7z" };

		const Engine::ScanBundleReport scan = Engine::ScanDependenciesRoot(cat, cfg, bundle.string());
		auto hasId = [](const std::vector<std::string>& v, const std::string& id) {
			return std::find(v.begin(), v.end(), id) != v.end();
		};
		CHECK(hasId(scan.foundLibs, "wxwidgets"));
		CHECK(hasId(scan.foundLibs, "boost"));
		CHECK(hasId(scan.foundLibs, "sqlite3mc"));
		CHECK(hasId(scan.foundLibs, "openssl"));
		CHECK(hasId(scan.foundLibs, "serial"));
		CHECK(hasId(scan.foundLibs, "openxlsx"));
		CHECK(hasId(scan.foundLibs, "libxls"));
		CHECK(hasId(scan.foundLibs, "muparser"));
		CHECK(hasId(scan.foundLibs, "exprtk"));
		CHECK(hasId(scan.foundLibs, "eigen"));
		CHECK(hasId(scan.foundLibs, "bit7z"));
		CHECK(cfg.deps["openssl"].folder == "openssl");
		CHECK(cfg.deps["serial"].folder == "wjwwood_serial");
		CHECK(cfg.deps["openxlsx"].folder == "OpenXLSX");
		CHECK(cfg.deps["libxls"].folder == "libxls");
		CHECK(cfg.deps["muparser"].folder == "muparser");
		CHECK(cfg.deps["exprtk"].folder == "exprtk");
		CHECK(cfg.deps["eigen"].folder == "eigen");
		CHECK(cfg.deps["bit7z"].folder == "bit7z");

		// VerifyLibrary works purely from sharedRoot without sourcePath or envVar
		Engine::DepSetting dsOnlyShared;
		dsOnlyShared.sharedRoot = bundle.string();
		dsOnlyShared.folder = "SQLite3MC";
		const Engine::DoctorEntry doc = Engine::VerifyLibrary(cat, "sqlite3mc", dsOnlyShared);
		CHECK(doc.found && doc.hasInclude && doc.hasLib);

		// VerifyLibrary detects arch-prefixed OpenSSL layout (x64/include + x64/lib)
		const std::filesystem::path archOssl = bundle / "OpenSSL_ArchOnly";
		std::filesystem::create_directories(archOssl / "x64" / "include" / "openssl", ec);
		std::filesystem::create_directories(archOssl / "x64" / "lib", ec);
		Engine::DepSetting dsArchOssl;
		dsArchOssl.sharedRoot = bundle.string();
		dsArchOssl.folder = "OpenSSL_ArchOnly";
		const Engine::DoctorEntry docOssl = Engine::VerifyLibrary(cat, "openssl", dsArchOssl);
		CHECK(docOssl.found && docOssl.hasInclude && docOssl.hasLib);

		const Engine::GenerateReport rep = Engine::Generate(cat, repoRoot, cfg);
		if (!rep.ok) {
			for (const auto& err : rep.errors) std::cerr << "Generate error: " << err << "\n";
		}
		CHECK(rep.ok);
		const std::string props = readText(outDir / "Directory.Build.props");
		CHECK(props.find("<WXWIN Condition=\"'$(WXWIN)' == ''\">$(DepRoot_wxwidgets)</WXWIN>") != std::string::npos);
		CHECK(props.find("<VC_WJWWOOD_SERIAL Condition=\"'$(VC_WJWWOOD_SERIAL)' == ''\">$(DepRoot_serial)</VC_WJWWOOD_SERIAL>") != std::string::npos);
		CHECK(props.find("<VC_OPENXLSX Condition=\"'$(VC_OPENXLSX)' == ''\">$(DepRoot_openxlsx)</VC_OPENXLSX>") != std::string::npos);
		CHECK(props.find("<VC_LIBXLS Condition=\"'$(VC_LIBXLS)' == ''\">$(DepRoot_libxls)</VC_LIBXLS>") != std::string::npos);
		CHECK(props.find("<VC_MUPARSER Condition=\"'$(VC_MUPARSER)' == ''\">$(DepRoot_muparser)</VC_MUPARSER>") != std::string::npos);
		CHECK(props.find("<VC_EXPRTK Condition=\"'$(VC_EXPRTK)' == ''\">$(DepRoot_exprtk)</VC_EXPRTK>") != std::string::npos);
		CHECK(props.find("<VC_EIGEN Condition=\"'$(VC_EIGEN)' == ''\">$(DepRoot_eigen)</VC_EIGEN>") != std::string::npos);
		CHECK(props.find("<VC_BIT7Z Condition=\"'$(VC_BIT7Z)' == ''\">$(DepRoot_bit7z)</VC_BIT7Z>") != std::string::npos);
		CHECK(props.find("ZMQ") == std::string::npos);
		const std::string targets = readText(outDir / "Directory.Build.targets");
		CHECK(targets.find("Condition=\"'$(LinkKind)'=='dll'\"") != std::string::npos);
		CHECK(targets.find("OPENXLSX_STATIC_DEFINE") != std::string::npos);
		CHECK(targets.find("MUPARSER_STATIC") != std::string::npos);
		CHECK(targets.find("$(_OpenXlsxDepLibs)") != std::string::npos);
		CHECK(targets.find("bcrypt.lib") != std::string::npos);
		CHECK(targets.find("oleaut32.lib") != std::string::npos);
		CHECK(targets.find("bit7z.lib") != std::string::npos);
		CHECK(targets.find("$(DepRoot_bit7z)\\$(ArchShort)\\$(DepConfig)\\bin\\*.dll") != std::string::npos);
		CHECK(targets.find("$(DepRoot_openxlsx)\\include\\OpenXLSX") != std::string::npos);
		CHECK(targets.find("OpenXLSX.dll") != std::string::npos);
		CHECK(targets.find("xlsreader.dll") != std::string::npos);
		CHECK(targets.find("muparser.dll") != std::string::npos);
		CHECK(std::filesystem::is_regular_file(outDir / "include" / "ExcelShowcasePanel.h"));
		CHECK(std::filesystem::is_regular_file(outDir / "include" / "MathShowcasePanel.h"));
		CHECK(std::filesystem::is_regular_file(outDir / "include" / "ArchivesFormatsShowcasePanel.h"));
		CHECK(readText(outDir / "include" / "ModuleShowcaseTabs.h").find("ExcelShowcasePanel") != std::string::npos);
		CHECK(readText(outDir / "include" / "ModuleShowcaseTabs.h").find("MathShowcasePanel") != std::string::npos);
		CHECK(readText(outDir / "include" / "ModuleShowcaseTabs.h").find("ArchivesFormatsShowcasePanel") != std::string::npos);
		CHECK(readText(outDir / "src_demo" / "ModuleDemos.h").find("DEMO_HAS_OPENXLSX") != std::string::npos);
		CHECK(readText(outDir / "src_demo" / "ModuleDemos.h").find("DEMO_HAS_LIBXLS") != std::string::npos);
		CHECK(readText(outDir / "src_demo" / "ModuleDemos.h").find("DEMO_HAS_MUPARSER") != std::string::npos);
		CHECK(readText(outDir / "src_demo" / "ModuleDemos.h").find("DEMO_HAS_EXPRTK") != std::string::npos);
		CHECK(readText(outDir / "src_demo" / "ModuleDemos.h").find("DEMO_HAS_EIGEN") != std::string::npos);
		const std::string iss = readText(outDir / "installer" / "BundleApp.iss");
		CHECK(iss.find("\\x64\\Release\\*.dll\"; DestDir: \"{app}\"; Flags: ignoreversion skipifsourcedoesntexist; Check: Is64BitInstallMode and IsStatic") != std::string::npos);

		const auto upBundle = Engine::UpgradeProject(cat, repoRoot, outDir.string(), false);
		CHECK(upBundle.ok);
		CHECK(std::filesystem::is_regular_file(outDir / "include" / "ExcelShowcasePanel.h"));
		CHECK(std::filesystem::is_regular_file(outDir / "include" / "MathShowcasePanel.h"));
		CHECK(std::filesystem::is_regular_file(outDir / "include" / "ArchivesFormatsShowcasePanel.h"));

		std::filesystem::remove_all(bundle, ec);
		std::filesystem::remove_all(outDir, ec);
	}

} // namespace

int main(int argc, char** argv) {
	testLibraryParsing();
	testLicenses();
	testResolver();
	if (argc > 1) {
		testRepoCatalog(argv[1]);
		testGenerator(argv[1]);
		testProjectConfigJson(argv[1]);
		testBundleDiscovery(argv[1]);
	}
	if (gFailed) {
		std::cerr << gFailed << " check(s) failed.\n";
		return 1;
	}
	std::cout << "All engine self-tests passed.\n";
	return 0;
}
