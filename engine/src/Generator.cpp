/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: MPL-2.0
 * This file is part of wxAppCreator (see LICENSE.md).
 */

#include "Generator.h"
#include "Json.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <random>
#include <set>
#include <sstream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace Engine {

	namespace {

		const char* kOldProjectGuid = "3F6B2A41-8C7D-4E59-9A1B-5D2C7E8F9A10";
		const char* kOldSolutionGuid = "9E4D1C2B-7A6F-4B83-A5C9-1F2E3D4C5B6A";
		const char* kCreatorVersion = "0.1.0";

		std::string randomGuidUpper() {
			std::random_device rd;
			std::mt19937_64 gen(rd());
			std::uniform_int_distribution<uint32_t> dist(0, 0xFFFFFFFFu);
			uint32_t d1 = dist(gen);
			uint16_t d2 = static_cast<uint16_t>(dist(gen));
			uint16_t d3 = static_cast<uint16_t>((dist(gen) & 0x0FFFu) | 0x4000u);
			uint16_t d4 = static_cast<uint16_t>((dist(gen) & 0x3FFFu) | 0x8000u);
			uint32_t d5a = dist(gen);
			uint16_t d5b = static_cast<uint16_t>(dist(gen));
			char buf[40];
			std::snprintf(buf, sizeof buf, "%08X-%04X-%04X-%04X-%08X%04X", d1, d2, d3, d4, d5a, d5b);
			return buf;
		}

		bool isValidIdentifier(const std::string& id) {
			if (id.empty()) return false;
			if (!std::isalpha(static_cast<unsigned char>(id[0])) && id[0] != '_') return false;
			for (char c : id) {
				if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_') return false;
			}
			return true;
		}

		std::string replaceAll(std::string s, const std::string& from, const std::string& to) {
			if (from.empty()) return s;
			size_t pos = 0;
			while ((pos = s.find(from, pos)) != std::string::npos) {
				s.replace(pos, from.size(), to);
				pos += to.size();
			}
			return s;
		}

		std::string escapeCppString(const std::string& s) {
			std::string o;
			for (char c : s) {
				if (c == '\\') o += "\\\\";
				else if (c == '"') o += "\\\"";
				else if (c == '\n') o += "\\n";
				else if (c == '\r') {}
				else o += c;
			}
			return o;
		}

		bool isTextFile(const fs::path& p) {
			static const std::set<std::string> exts = {
				".h", ".hpp", ".c", ".cpp", ".rc", ".sln", ".vcxproj", ".filters",
				".props", ".xml", ".md", ".txt", ".iss", ".bat", ".ps1", ".json",
				".yml", ".yaml", ".gitignore", ".gitattributes"
			};
			const std::string ext = p.extension().string();
			if (exts.count(ext)) return true;
			const std::string name = p.filename().string();
			return name == ".gitignore" || name == ".gitattributes" || name == "Doxyfile";
		}

		bool shouldSkipSkeletonPath(const fs::path& rel, bool includeInstaller) {
			const std::string s = rel.generic_string();
			if (s.empty()) return false;
			auto startsWith = [&](const std::string& p) {
				return s == p || s.rfind(p + "/", 0) == 0;
			};
			if (startsWith("Builds") || startsWith("obj") || startsWith(".vs") || startsWith("docs"))
				return true;
			if (startsWith("installer/old_installer")) return true;
			if (!includeInstaller && startsWith("installer")) return true;
			if (s == "BuildCounter.txt" || s == "include/GeneratedBuildInfo.h" || s == "LICENSE.md") return true;
			if (rel.extension() == ".user" || rel.extension() == ".suo") return true;
			return false;
		}

		bool readAll(const fs::path& p, std::string& out) {
			std::ifstream f(p, std::ios::binary);
			if (!f) return false;
			std::ostringstream ss;
			ss << f.rdbuf();
			out = ss.str();
			return true;
		}

		bool writeAll(const fs::path& p, const std::string& data) {
			std::error_code ec;
			fs::create_directories(p.parent_path(), ec);
			std::ofstream f(p, std::ios::binary);
			if (!f) return false;
			f.write(data.data(), static_cast<std::streamsize>(data.size()));
			return static_cast<bool>(f);
		}

		std::string getEnvValue(const std::string& name) {
			if (const char* val = std::getenv(name.c_str()); val && *val) return val;
#ifdef _WIN32
			auto queryReg = [&](HKEY root, const char* subkey) -> std::string {
				char buf[32768];
				DWORD sz = sizeof(buf);
				DWORD type = 0;
				if (::RegGetValueA(root, subkey, name.c_str(), RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, &type, buf, &sz) == ERROR_SUCCESS && sz > 1) {
					return std::string(buf);
				}
				return {};
			};
			if (std::string v = queryReg(HKEY_CURRENT_USER, "Environment"); !v.empty()) return v;
			if (std::string v = queryReg(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment"); !v.empty()) return v;
#endif
			return {};
		}

		void setAppInfoField(std::string& src, const std::string& key, const std::string& value) {
			const std::string needle = "inline constexpr const char* " + key + " =";
			const size_t pos = src.find(needle);
			if (pos == std::string::npos) return;
			const size_t semi = src.find(';', pos);
			if (semi == std::string::npos) return;
			const std::string replacement = needle + " \"" + escapeCppString(value) + "\"";
			src.replace(pos, semi - pos, replacement);
		}

		std::string licenseDisplayName(const std::string& spdx) {
			for (const auto& opt : AppLicenseOptions()) {
				if (opt.spdx == spdx) return opt.name + " (" + opt.spdx + ")";
			}
			return spdx;
		}

		std::string buildLicenseFile(const ProjectConfig& cfg) {
			const std::string holder = cfg.holder.empty() ? cfg.author : cfg.holder;
			if (cfg.licenseSpdx == "LicenseRef-Proprietary") {
				return "# License\n\nCopyright (C) " + cfg.year + " " + holder +
					". All rights reserved.\n\nThis software is proprietary; no part may be copied, "
					"modified, or distributed without prior written permission.\n";
			}
			if (cfg.licenseSpdx == "MIT") {
				return "MIT License\n\nCopyright (c) " + cfg.year + " " + holder +
					"\n\nPermission is hereby granted, free of charge, to any person obtaining a copy "
					"of this software and associated documentation files (the \"Software\"), to deal "
					"in the Software without restriction, including without limitation the rights "
					"to use, copy, modify, merge, publish, distribute, sublicense, and/or sell "
					"copies of the Software, and to permit persons to whom the Software is furnished "
					"to do so, subject to the following conditions:\n\n"
					"The above copyright notice and this permission notice shall be included in all "
					"copies or substantial portions of the Software.\n\n"
					"THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND.\n";
			}
			return "# License\n\nCopyright (C) " + cfg.year + " " + holder + ".\nSPDX-License-Identifier: " +
				cfg.licenseSpdx + "\n";
		}

		std::string buildNoticeFile(const ProjectConfig& cfg) {
			const std::string holder = cfg.author.empty() ? cfg.appName : cfg.author;
			return "NOTICE\n\n"
				+ cfg.appName + " - Copyright (C) " + cfg.year + " " + holder + "\n"
				"Project License (SPDX): " + cfg.licenseSpdx + "\n\n"
				"This project was generated using wxAppCreator and builds upon the\n"
				"wxAppTemplate (skeleton) kit by Fation Coga, licensed under the\n"
				"Mozilla Public License, v. 2.0 (MPL-2.0): https://mozilla.org/MPL/2.0/\n\n"
				"Obligations:\n"
				"  1. Retain this NOTICE attribution when distributing this software or template.\n"
				"  2. Modifications to existing MPL-2.0 template files must remain under MPL-2.0;\n"
				"     your own application files may use any license (including commercial).\n"
				"  3. Comply with the licenses of all enabled third-party libraries\n"
				"     (see THIRD-PARTY-NOTICES.md).\n";
		}

		std::string pruneSln(const std::string& sln, const std::set<std::string>& keptKeys) {
			std::istringstream in(sln);
			std::ostringstream out;
			std::string line;
			while (std::getline(in, line)) {
				bool drop = false;
				for (const auto& bt : AllBuildTargets()) {
					const std::string key = bt.config + "|" + bt.platform;
					if (!keptKeys.count(key) && line.find(key) != std::string::npos) {
						drop = true;
						break;
					}
				}
				if (!drop) out << line << "\n";
			}
			return out.str();
		}

		std::string pruneVcxproj(const std::string& xml, const std::set<std::string>& keptKeys) {
			std::string out = xml;
			for (const auto& bt : AllBuildTargets()) {
				const std::string key = bt.config + "|" + bt.platform;
				if (keptKeys.count(key)) continue;
				const std::string cond = "'$(Configuration)|$(Platform)'=='" + key + "'";
				const std::string inc = "Include=\"" + key + "\"";

				// Remove single-line or multi-line tags matching cond or inc.
				for (const char* tagName : { "ProjectConfiguration", "PropertyGroup", "ImportGroup", "ItemDefinitionGroup" }) {
					const std::string tag(tagName);
					const std::string openPrefix = "<" + tag;
					const std::string closeTag = "</" + tag + ">";
					size_t search = 0;
					while ((search = out.find(openPrefix, search)) != std::string::npos) {
						const size_t gt = out.find('>', search);
						if (gt == std::string::npos) break;
						const std::string header = out.substr(search, gt - search + 1);
						if (header.find(cond) != std::string::npos || header.find(inc) != std::string::npos) {
							const size_t end = out.find(closeTag, gt);
							if (end == std::string::npos) break;
							size_t eraseEnd = end + closeTag.size();
							while (eraseEnd < out.size() && (out[eraseEnd] == '\r' || out[eraseEnd] == '\n')) ++eraseEnd;
							out.erase(search, eraseEnd - search);
							continue;
						}
						search = gt + 1;
					}
				}
			}
			return out;
		}

		std::string injectModuleFilesIntoVcxproj(const std::string& xml, const std::vector<std::string>& files) {
			std::string headers = "    <ClInclude Include=\"include\\ThemeDefaults.h\" />\n";
			std::string sources;
			for (const auto& f : files) {
				std::string win = replaceAll(f, "/", "\\");
				if (win.size() >= 2 && win.substr(win.size() - 2) == ".h") {
					if (xml.find(win) == std::string::npos)
						headers += "    <ClInclude Include=\"" + win + "\" />\n";
				}
				else if (win.size() >= 4 && win.substr(win.size() - 4) == ".cpp") {
					if (xml.find(win) == std::string::npos)
						sources += "    <ClCompile Include=\"" + win + "\" />\n";
				}
			}
			std::string out = xml;
			if (!headers.empty()) {
				const size_t pos = out.find("<ClInclude Include=");
				if (pos != std::string::npos) out.insert(pos, headers);
			}
			if (!sources.empty()) {
				const size_t pos = out.find("<ClCompile Include=");
				if (pos != std::string::npos) out.insert(pos, sources);
			}
			return out;
		}

		std::string injectModuleFilesIntoFilters(const std::string& xml, const std::vector<std::string>& files) {
			std::string headers = "    <ClInclude Include=\"include\\ThemeDefaults.h\"><Filter>Header Files</Filter></ClInclude>\n";
			std::string sources;
			for (const auto& f : files) {
				std::string win = replaceAll(f, "/", "\\");
				if (win.size() >= 2 && win.substr(win.size() - 2) == ".h") {
					if (xml.find(win) == std::string::npos)
						headers += "    <ClInclude Include=\"" + win + "\"><Filter>Header Files</Filter></ClInclude>\n";
				}
				else if (win.size() >= 4 && win.substr(win.size() - 4) == ".cpp") {
					if (xml.find(win) == std::string::npos)
						sources += "    <ClCompile Include=\"" + win + "\"><Filter>Source Files</Filter></ClCompile>\n";
				}
			}
			std::string out = xml;
			if (!sources.empty()) {
				const size_t pos = out.find("<ClCompile Include=");
				if (pos != std::string::npos) out.insert(pos, sources);
			}
			if (!headers.empty()) {
				const size_t pos = out.find("<ClInclude Include=");
				if (pos != std::string::npos) out.insert(pos, headers);
			}
			return out;
		}

		std::string injectDemoProjectIntoSln(const std::string& sln, const std::string& demoGuid,
			const std::set<std::string>& keptKeys) {
			std::string out = sln;
			const std::string projBlock =
				"Project(\"{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}\") = \"libsDemo\", \"libsDemo.vcxproj\", \"{" + demoGuid + "}\"\n"
				"EndProject\n";
			const size_t globalPos = out.find("Global");
			if (globalPos != std::string::npos) {
				out.insert(globalPos, projBlock);
			}
			std::ostringstream cfgLines;
			for (const auto& bt : AllBuildTargets()) {
				const std::string key = bt.config + "|" + bt.platform;
				if (!keptKeys.count(key)) continue;
				cfgLines << "\t\t{" << demoGuid << "}." << key << ".ActiveCfg = " << key << "\n"
				         << "\t\t{" << demoGuid << "}." << key << ".Build.0 = " << key << "\n";
			}
			const size_t postSlnPos = out.find("GlobalSection(ProjectConfigurationPlatforms) = postSolution");
			if (postSlnPos != std::string::npos) {
				const size_t endSec = out.find("EndGlobalSection", postSlnPos);
				if (endSec != std::string::npos) {
					out.insert(endSec, cfgLines.str());
				}
			}
			return out;
		}

		std::string buildLibsDemoVcxproj(const std::string& baseVcxproj, const std::string& mainIdentifier,
			const std::string& mainAppName, const std::string& mainGuid, const std::string& demoGuid,
			const std::string& relUpWin) {
			std::string xml = baseVcxproj;
			xml = replaceAll(xml, mainGuid, demoGuid);
			xml = replaceAll(xml, "<RootNamespace>" + mainIdentifier + "</RootNamespace>", "<RootNamespace>libsDemo</RootNamespace>");
			xml = replaceAll(xml, "<ProjectName>" + mainIdentifier + "</ProjectName>", "<ProjectName>libsDemo</ProjectName>");
			xml = replaceAll(xml, "<AppExeBaseName>" + mainAppName + "</AppExeBaseName>", "<AppExeBaseName>libsDemo</AppExeBaseName>");
			// Non-strict dependency checking + distinct IntDir so parallel builds never collide
			const std::string propHook = "<TargetName>$(AppExeBaseName)</TargetName>";
			xml = replaceAll(xml, propHook,
				"<StrictDependencies>false</StrictDependencies>\n    <TargetName>libsDemo</TargetName>");
			xml = replaceAll(xml, "<IntDir>" + relUpWin + "obj\\$(Platform)\\$(Configuration)\\</IntDir>",
				"<IntDir>" + relUpWin + "obj\\libsDemo\\$(Platform)\\$(Configuration)\\</IntDir>");

			// Replace all ClCompile items with only src_demo\LibsDemoApp.cpp + self-contained core utils
			const size_t firstCompile = xml.find("<ClCompile Include=");
			if (firstCompile != std::string::npos) {
				const size_t itemGroupStart = xml.rfind("<ItemGroup>", firstCompile);
				const size_t itemGroupEnd = xml.find("</ItemGroup>", firstCompile);
				if (itemGroupStart != std::string::npos && itemGroupEnd != std::string::npos) {
					std::ostringstream items;
					items << "<ItemGroup>\n"
					      << "    <ClCompile Include=\"" << relUpWin << "src_demo\\LibsDemoApp.cpp\" />\n"
					      << "    <ClCompile Include=\"" << relUpWin << "src\\HashUtils.cpp\" />\n"
					      << "    <ClCompile Include=\"" << relUpWin << "src\\HexUtils.cpp\" />\n"
					      << "    <ClCompile Include=\"" << relUpWin << "src\\TextUtils.cpp\" />\n"
					      << "    <ClCompile Include=\"" << relUpWin << "src\\TimeUtils.cpp\" />\n"
					      << "  </ItemGroup>";
					xml.replace(itemGroupStart, (itemGroupEnd + 12) - itemGroupStart, items.str());
				}
			}
			// Replace all ClInclude items with src_demo\ModuleDemos.h
			const size_t firstInc = xml.find("<ClInclude Include=");
			if (firstInc != std::string::npos) {
				const size_t itemGroupStart = xml.rfind("<ItemGroup>", firstInc);
				const size_t itemGroupEnd = xml.find("</ItemGroup>", firstInc);
				if (itemGroupStart != std::string::npos && itemGroupEnd != std::string::npos) {
					std::ostringstream items;
					items << "<ItemGroup>\n"
					      << "    <ClInclude Include=\"" << relUpWin << "src_demo\\ModuleDemos.h\" />\n"
					      << "  </ItemGroup>";
					xml.replace(itemGroupStart, (itemGroupEnd + 12) - itemGroupStart, items.str());
				}
			}
			return xml;
		}

		std::string buildLibsDemoFilters(const std::string& relUpWin) {
			std::ostringstream ss;
			ss << "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
			   << "<Project ToolsVersion=\"4.0\" xmlns=\"http://schemas.microsoft.com/developer/msbuild/2003\">\n"
			   << "  <ItemGroup>\n"
			   << "    <Filter Include=\"Source Files\"><UniqueIdentifier>{4FC737F1-C7A5-4376-A066-2A32D752A2FF}</UniqueIdentifier></Filter>\n"
			   << "    <Filter Include=\"Header Files\"><UniqueIdentifier>{93995380-89BD-4b04-88EB-625FBE52EBFB}</UniqueIdentifier></Filter>\n"
			   << "  </ItemGroup>\n"
			   << "  <ItemGroup>\n"
			   << "    <ClCompile Include=\"" << relUpWin << "src_demo\\LibsDemoApp.cpp\"><Filter>Source Files</Filter></ClCompile>\n"
			   << "    <ClCompile Include=\"" << relUpWin << "src\\HashUtils.cpp\"><Filter>Source Files</Filter></ClCompile>\n"
			   << "    <ClCompile Include=\"" << relUpWin << "src\\HexUtils.cpp\"><Filter>Source Files</Filter></ClCompile>\n"
			   << "    <ClCompile Include=\"" << relUpWin << "src\\TextUtils.cpp\"><Filter>Source Files</Filter></ClCompile>\n"
			   << "    <ClCompile Include=\"" << relUpWin << "src\\TimeUtils.cpp\"><Filter>Source Files</Filter></ClCompile>\n"
			   << "  </ItemGroup>\n"
			   << "  <ItemGroup>\n"
			   << "    <ClInclude Include=\"" << relUpWin << "src_demo\\ModuleDemos.h\"><Filter>Header Files</Filter></ClInclude>\n"
			   << "  </ItemGroup>\n"
			   << "</Project>\n";
			return ss.str();
		}

		bool needsGrpcIsolation(const Resolution& res) {
			const auto hasLib = [&](const char* id) {
				return std::find(res.libraries.begin(), res.libraries.end(), id) != res.libraries.end();
			};
			if (!hasLib("grpc")) return false;
			return hasLib("abseil") || hasLib("protobuf") || hasLib("zlib") ||
				hasLib("openssl") || hasLib("podofo") || hasLib("libcurl") ||
				hasLib("ixwebsocket") || hasLib("libssh2") || hasLib("sqlcipher") ||
				hasLib("postgresql");
		}

		std::string buildGrpcBridgeCpp() {
			return R"CPP(// Auto-generated by wxAppCreator: isolates gRPC (and its bundled Abseil/Protobuf/BoringSSL)
// in its own DLL boundary so standalone abseil, protobuf, openssl, and zlib never collide.
#if defined(_MSC_VER)
#pragma warning(push, 0)
#pragma warning(disable: 4100 4127 4146 4244 4245 4267 4458 4702 4706 4996)
#endif
#include <grpcpp/grpcpp.h>
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

#include <cstdio>
#include <string>

#ifdef _WIN32
#define GRPC_BRIDGE_EXPORT __declspec(dllexport)
#else
#define GRPC_BRIDGE_EXPORT __attribute__((visibility("default")))
#endif

extern "C" GRPC_BRIDGE_EXPORT int wxAppGrpcProbe(char* buf, int bufCap) {
	if (!buf || bufCap <= 0) return 0;
	try {
		grpc::ChannelArguments args;
		args.SetMaxReceiveMessageSize(16 * 1024 * 1024);
		auto ch = grpc::CreateCustomChannel("127.0.0.1:50051", grpc::InsecureChannelCredentials(), args);
		const std::string ver = grpc::Version();
		const int st = static_cast<int>(ch->GetState(false));
		return std::snprintf(buf, static_cast<size_t>(bufCap), "[gRPC %s] channel created (state=%d)\n", ver.c_str(), st);
	} catch (...) {
		return std::snprintf(buf, static_cast<size_t>(bufCap), "[gRPC] channel creation threw an exception\n");
	}
}
)CPP";
		}

		std::string buildGrpcBridgeVcxproj(const std::string& relUpWin) {
			std::ostringstream ss;
			ss << "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
			   << "<Project DefaultTargets=\"Build\" xmlns=\"http://schemas.microsoft.com/developer/msbuild/2003\">\n"
			   << "  <ItemGroup Label=\"ProjectConfigurations\">\n";
			for (const auto& bt : AllBuildTargets()) {
				ss << "    <ProjectConfiguration Include=\"" << bt.config << "|" << bt.platform << "\">\n"
				   << "      <Configuration>" << bt.config << "</Configuration>\n"
				   << "      <Platform>" << bt.platform << "</Platform>\n"
				   << "    </ProjectConfiguration>\n";
			}
			ss << "  </ItemGroup>\n"
			   << "  <PropertyGroup Label=\"Globals\">\n"
			   << "    <VCProjectVersion>17.0</VCProjectVersion>\n"
			   << "    <Keyword>Win32Proj</Keyword>\n"
			   << "    <ProjectGuid>{9E4A6C1B-7F2D-4B8A-8E51-3C9B4D2A7F60}</ProjectGuid>\n"
			   << "    <RootNamespace>GrpcBridge</RootNamespace>\n"
			   << "    <ProjectName>GrpcBridge</ProjectName>\n"
			   << "    <WindowsTargetPlatformVersion>10.0</WindowsTargetPlatformVersion>\n"
			   << "    <ImportThirdPartyDeps>false</ImportThirdPartyDeps>\n"
			   << "  </PropertyGroup>\n"
			   << "  <Import Project=\"$(VCTargetsPath)\\Microsoft.Cpp.Default.props\" />\n";
			for (const auto& bt : AllBuildTargets()) {
				const bool dbg = (bt.config.rfind("Debug", 0) == 0);
				ss << "  <PropertyGroup Condition=\"'$(Configuration)|$(Platform)'=='" << bt.config << "|" << bt.platform << "'\" Label=\"Configuration\">\n"
				   << "    <ConfigurationType>DynamicLibrary</ConfigurationType>\n"
				   << "    <UseDebugLibraries>" << (dbg ? "true" : "false") << "</UseDebugLibraries>\n"
				   << "    <PlatformToolset>$(DefaultPlatformToolset)</PlatformToolset>\n"
				   << "    <CharacterSet>Unicode</CharacterSet>\n"
				   << "    <WholeProgramOptimization>false</WholeProgramOptimization>\n"
				   << "  </PropertyGroup>\n";
			}
			ss << "  <Import Project=\"$(VCTargetsPath)\\Microsoft.Cpp.props\" />\n"
			   << "  <ImportGroup Label=\"PropertySheets\">\n"
			   << "    <Import Project=\"$(UserRootDir)\\Microsoft.Cpp.$(Platform).user.props\" Condition=\"exists('$(UserRootDir)\\Microsoft.Cpp.$(Platform).user.props')\" Label=\"LocalAppDataPlatform\" />\n"
			   << "  </ImportGroup>\n"
			   << "  <PropertyGroup>\n"
			   << "    <TargetName>GrpcBridge</TargetName>\n"
			   << "    <OutDir>$(MSBuildProjectDirectory)\\" << relUpWin << "Builds\\$(Platform)\\$(Configuration)\\</OutDir>\n"
			   << "    <IntDir>$(MSBuildProjectDirectory)\\" << relUpWin << "obj\\GrpcBridge\\$(Platform)\\$(Configuration)\\</IntDir>\n"
			   << "    <_GrpcBridgeLibDir Condition=\"Exists('$(DepRoot_grpc)\\$(ArchShort)\\$(DepConfig)\\lib')\">$(DepRoot_grpc)\\$(ArchShort)\\$(DepConfig)\\lib</_GrpcBridgeLibDir>\n"
			   << "    <_GrpcBridgeLibDir Condition=\"'$(_GrpcBridgeLibDir)'=='' And Exists('$(DepRoot_grpc)\\$(ArchShort)\\$(DepConfig)\\dll')\">$(DepRoot_grpc)\\$(ArchShort)\\$(DepConfig)\\dll</_GrpcBridgeLibDir>\n"
			   << "    <_GrpcBridgeLibDir Condition=\"'$(_GrpcBridgeLibDir)'=='' And Exists('$(DepRoot_grpc)\\lib')\">$(DepRoot_grpc)\\lib</_GrpcBridgeLibDir>\n"
			   << "    <_GrpcBridgeLibs Condition=\"'$(_GrpcBridgeLibDir)'!=''\">$([System.IO.Directory]::GetFiles('$(_GrpcBridgeLibDir)', '*.lib'))</_GrpcBridgeLibs>\n"
			   << "  </PropertyGroup>\n"
			   << "  <ItemDefinitionGroup>\n"
			   << "    <ClCompile>\n"
			   << "      <WarningLevel>Level3</WarningLevel>\n"
			   << "      <SDLCheck>false</SDLCheck>\n"
			   << "      <ConformanceMode>true</ConformanceMode>\n"
			   << "      <LanguageStandard>stdcpp17</LanguageStandard>\n"
			   << "      <DisableSpecificWarnings>4251;4996;%(DisableSpecificWarnings)</DisableSpecificWarnings>\n"
			   << "      <PreprocessorDefinitions>WIN32;WIN32_LEAN_AND_MEAN;NOMINMAX;_WINDOWS;_USRDLL;_CRT_SECURE_NO_WARNINGS;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n"
			   << "      <PreprocessorDefinitions Condition=\"$(Configuration.StartsWith('Debug'))\">_DEBUG;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n"
			   << "      <PreprocessorDefinitions Condition=\"!$(Configuration.StartsWith('Debug'))\">NDEBUG;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n"
			   << "      <AdditionalIncludeDirectories>$(DepRoot_grpc)\\include;%(AdditionalIncludeDirectories)</AdditionalIncludeDirectories>\n"
			   << "      <AdditionalOptions>/utf-8 /bigobj %(AdditionalOptions)</AdditionalOptions>\n"
			   << "    </ClCompile>\n"
			   << "    <Link>\n"
			   << "      <SubSystem>Windows</SubSystem>\n"
			   << "      <GenerateDebugInformation>true</GenerateDebugInformation>\n"
			   << "      <AdditionalOptions>/ignore:4099 /ignore:4098 /ignore:4075 %(AdditionalOptions)</AdditionalOptions>\n"
			   << "      <AdditionalDependencies>$(_GrpcBridgeLibs);ws2_32.lib;crypt32.lib;%(AdditionalDependencies)</AdditionalDependencies>\n"
			   << "    </Link>\n"
			   << "  </ItemDefinitionGroup>\n"
			   << "  <ItemGroup>\n"
			   << "    <ClCompile Include=\"" << relUpWin << "src_grpc\\GrpcBridge.cpp\" />\n"
			   << "  </ItemGroup>\n"
			   << "  <Import Project=\"$(VCTargetsPath)\\Microsoft.Cpp.targets\" />\n"
			   << "  <Target Name=\"CheckGrpcBridgeDependencies\" BeforeTargets=\"PrepareForBuild\">\n"
			   << "    <Error Condition=\"!Exists('$(DepRoot_grpc)')\" Text=\"[wxAppCreator] FAIL-FAST: Library 'gRPC C++' (grpc) not found at '$(DepRoot_grpc)' (env var: VC_GRPC).\" />\n"
			   << "    <Error Condition=\"'$(_GrpcBridgeLibs)'==''\" Text=\"[wxAppCreator] FAIL-FAST: No gRPC $(Platform) ($(ArchShort)/$(DepConfig)) .lib files found under '$(DepRoot_grpc)'. Remove $(Platform) from builds or install $(ArchShort) gRPC libraries.\" />\n"
			   << "  </Target>\n"
			   << "  <Target Name=\"CopyGrpcBridgeDlls\" AfterTargets=\"Build\">\n"
			   << "    <Exec Condition=\"'$(_GrpcBridgeLibDir)'!='' And $(_GrpcBridgeLibDir.EndsWith('dll'))\" Command=\"if exist &quot;$(_GrpcBridgeLibDir)\\*.dll&quot; xcopy /y /d &quot;$(_GrpcBridgeLibDir)\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n"
			   << "  </Target>\n"
			   << "</Project>\n";
			return ss.str();
		}

		std::string buildSrcDemoModuleDemosH() {
			return R"CPP(/*
 * Generated by wxAppCreator - non-strict companion demo header (src_demo/ModuleDemos.h).
 * This file belongs ONLY to the libsDemo project; your main application in src/ does not include it.
 */

#pragma once

#include <sstream>
#include <string>

#include "HashUtils.h"
#include "HexUtils.h"

#ifdef APP_WITH_JSON
#if __has_include("Json.h")
#include "Json.h"
#define DEMO_HAS_JSON 1
#endif
#endif

#ifdef APP_WITH_BOOST
#if __has_include(<boost/version.hpp>)
#include <boost/version.hpp>
#define DEMO_HAS_BOOST 1
#else
#pragma message("NOTE: [libsDemo] <boost/version.hpp> not found - check VC_BOOST")
#endif
#endif

#ifdef APP_WITH_LIBUSB
#if __has_include(<libusb.h>)
#include <libusb.h>
#define DEMO_HAS_LIBUSB 1
#else
#pragma message("NOTE: [libsDemo] <libusb.h> not found - check VC_LIBUSB")
#endif
#endif

#ifdef APP_WITH_LUA
#if __has_include(<lua.h>)
extern "C" {
#include <lua.h>
}
#define DEMO_HAS_LUA 1
#else
#pragma message("NOTE: [libsDemo] <lua.h> not found - check VC_LUA")
#endif
#endif

#ifdef APP_WITH_VAULT
#if __has_include(<sodium.h>)
#include <sodium.h>
#define DEMO_HAS_SODIUM 1
#else
#pragma message("NOTE: [libsDemo] <sodium.h> not found - check VC_SODIUM")
#endif
#endif

#ifdef APP_WITH_PDF
#if __has_include(<podofo/podofo.h>)
#include <podofo/podofo.h>
#define DEMO_HAS_PODOFO 1
#else
#pragma message("NOTE: [libsDemo] <podofo/podofo.h> not found - check VC_PODOFO")
#endif
#endif

#ifdef APP_WITH_SQLITE3MC
#if __has_include("sqlite3mc.h")
#include "sqlite3mc.h"
#define DEMO_HAS_SQLITE3MC 1
#else
#pragma message("NOTE: [libsDemo] sqlite3mc.h not found - check VC_SQLITE_3MC")
#endif
#endif

#ifdef APP_WITH_WXGRAPH
#if __has_include(<wxGraph/WxGraphExport.h>)
#include <wxGraph/WxGraphExport.h>
#define DEMO_HAS_WXGRAPH 1
#else
#pragma message("NOTE: [libsDemo] <wxGraph/WxGraphExport.h> not found - check VC_WXGRAPH")
#endif
#endif

#ifdef APP_WITH_OPENXLSX
#if __has_include(<OpenXLSX/OpenXLSX.hpp>) || __has_include(<OpenXLSX.hpp>)
#define DEMO_HAS_OPENXLSX 1
#else
#pragma message("NOTE: [libsDemo] OpenXLSX.hpp not found - check VC_OPENXLSX")
#endif
#endif

#ifdef APP_WITH_LIBXLS
#if __has_include(<xls.h>)
#define DEMO_HAS_LIBXLS 1
#else
#pragma message("NOTE: [libsDemo] <xls.h> not found - check VC_LIBXLS")
#endif
#endif

#ifdef APP_WITH_MUPARSER
#if __has_include(<muParser.h>)
#define DEMO_HAS_MUPARSER 1
#else
#pragma message("NOTE: [libsDemo] <muParser.h> not found - check VC_MUPARSER")
#endif
#endif

#ifdef APP_WITH_EXPRTK
#if __has_include(<exprtk.hpp>)
#define DEMO_HAS_EXPRTK 1
#else
#pragma message("NOTE: [libsDemo] <exprtk.hpp> not found - check VC_EXPRTK")
#endif
#endif

#ifdef APP_WITH_EIGEN
#if __has_include(<Eigen/Dense>)
#define DEMO_HAS_EIGEN 1
#else
#pragma message("NOTE: [libsDemo] <Eigen/Dense> not found - check VC_EIGEN")
#endif
#endif

namespace ModuleDemos {

	inline std::string BuildReport() {
		std::ostringstream ss;
		ss << "============================================================\n"
		   << "  libsDemo - Libraries & Modules Status Report\n"
		   << "============================================================\n\n"
		   << "[Core Utils]\n"
		   << "  - SHA-256(\"abc\"): " << Utils::Hash::sha256Hex("abc") << "\n"
		   << "  - SHA-512(\"abc\"): " << Utils::Hash::sha512Hex("abc").substr(0, 32) << "...\n\n"
		   << "[Selected Libraries & Modules]\n";

#ifdef APP_WITH_SERIAL
#if __has_include(<serial/serial.h>)
		ss << "  - Serial Port (VC_WJWWOOD_SERIAL) : OK (headers found)\n";
#else
		ss << "  - Serial Port (VC_WJWWOOD_SERIAL) : MISSING HEADERS\n";
#endif
#endif

#ifdef APP_WITH_SQLITE_PLAIN
#if __has_include(<sqlite3.h>)
		ss << "  - SQLite3 Plain (VC_SQLITE)       : OK (headers found)\n";
#else
		ss << "  - SQLite3 Plain (VC_SQLITE)       : MISSING HEADERS\n";
#endif
#endif

#ifdef APP_WITH_SQLITE3MC
#ifdef DEMO_HAS_SQLITE3MC
		ss << "  - SQLite3MC (VC_SQLITE_3MC)       : OK (headers found)\n";
#else
		ss << "  - SQLite3MC (VC_SQLITE_3MC)       : MISSING HEADERS\n";
#endif
#endif

#ifdef APP_WITH_VAULT
#ifdef DEMO_HAS_SODIUM
		ss << "  - libsodium (VC_SODIUM)           : OK (header v" << SODIUM_VERSION_STRING << ")\n";
#else
		ss << "  - libsodium (VC_SODIUM)           : MISSING HEADERS\n";
#endif
#endif

#ifdef APP_WITH_PDF
#ifdef DEMO_HAS_PODOFO
		ss << "  - PoDoFo (VC_PODOFO)              : OK (header v" << PODOFO_VERSION_MAJOR << "." << PODOFO_VERSION_MINOR << "." << PODOFO_VERSION_PATCH << ")\n";
#else
		ss << "  - PoDoFo (VC_PODOFO)              : MISSING HEADERS\n";
#endif
#endif

#ifdef APP_WITH_BOOST
#ifdef DEMO_HAS_BOOST
		ss << "  - Boost (VC_BOOST)                : OK (header v" << (BOOST_VERSION / 100000) << "." << ((BOOST_VERSION / 100) % 1000) << "." << (BOOST_VERSION % 100) << ")\n";
#else
		ss << "  - Boost (VC_BOOST)                : MISSING HEADERS\n";
#endif
#endif

#ifdef APP_WITH_LIBUSB
#ifdef DEMO_HAS_LIBUSB
		ss << "  - libusb (VC_LIBUSB)              : OK (header API " << LIBUSB_API_VERSION << ")\n";
#else
		ss << "  - libusb (VC_LIBUSB)              : MISSING HEADERS\n";
#endif
#endif

#ifdef APP_WITH_LUA
#ifdef DEMO_HAS_LUA
		ss << "  - Lua (VC_LUA)                    : OK (" << LUA_RELEASE << ")\n";
#else
		ss << "  - Lua (VC_LUA)                    : MISSING HEADERS\n";
#endif
#endif

#ifdef APP_WITH_JSON
#ifdef DEMO_HAS_JSON
		{
			Json::Value v;
			const bool ok = Json::parse(R"({"ok":true,"n":42})", v) && v["ok"].boolean() && v["n"].integer() == 42;
			ss << "  - JSON                            : " << (ok ? "OK (round-trip passed)" : "ERROR") << "\n";
		}
#endif
#endif

#ifdef APP_WITH_WXGRAPH
#ifdef DEMO_HAS_WXGRAPH
		ss << "  - wxGraph (VC_WXGRAPH)            : OK (headers found)\n";
#else
		ss << "  - wxGraph (VC_WXGRAPH)            : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_OPENXLSX
#ifdef DEMO_HAS_OPENXLSX
		ss << "  - OpenXLSX-NX (VC_OPENXLSX)       : OK (headers found)\n";
#else
		ss << "  - OpenXLSX-NX (VC_OPENXLSX)       : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_LIBXLS
#ifdef DEMO_HAS_LIBXLS
		ss << "  - libxls (VC_LIBXLS)              : OK (headers found)\n";
#else
		ss << "  - libxls (VC_LIBXLS)              : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_MUPARSER
#ifdef DEMO_HAS_MUPARSER
		ss << "  - muParser (VC_MUPARSER)          : OK (headers found)\n";
#else
		ss << "  - muParser (VC_MUPARSER)          : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_EXPRTK
#ifdef DEMO_HAS_EXPRTK
		ss << "  - ExprTk (VC_EXPRTK)              : OK (headers found)\n";
#else
		ss << "  - ExprTk (VC_EXPRTK)              : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_EIGEN
#ifdef DEMO_HAS_EIGEN
		ss << "  - Eigen (VC_EIGEN)                : OK (headers found)\n";
#else
		ss << "  - Eigen (VC_EIGEN)                : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_ZLIB
#if __has_include(<zlib.h>)
		ss << "  - zlib (VC_ZLIB)                  : OK (headers found)\n";
#else
		ss << "  - zlib (VC_ZLIB)                  : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_FREETYPE
#if __has_include(<ft2build.h>)
		ss << "  - FreeType (VC_FREETYPE)          : OK (headers found)\n";
#else
		ss << "  - FreeType (VC_FREETYPE)          : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_ZSTD
#if __has_include(<zstd.h>)
		ss << "  - Zstandard (VC_ZSTD)             : OK (headers found)\n";
#else
		ss << "  - Zstandard (VC_ZSTD)             : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_MINIZIP
#if __has_include(<mz.h>)
		ss << "  - minizip-ng (VC_MINIZIP)         : OK (headers found)\n";
#else
		ss << "  - minizip-ng (VC_MINIZIP)         : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_BIT7Z
#if __has_include(<bit7z/bit7z.hpp>) || __has_include(<bit7z/bitarchivewriter.hpp>)
		ss << "  - bit7z / 7-Zip (VC_BIT7Z)        : OK (headers found)\n";
#else
		ss << "  - bit7z / 7-Zip (VC_BIT7Z)        : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_LIBPNG
#if __has_include(<png.h>) || __has_include(<libpng16/png.h>) || __has_include(<libpng18/png.h>)
		ss << "  - libpng (VC_LIBPNG)              : OK (headers found)\n";
#else
		ss << "  - libpng (VC_LIBPNG)              : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_LIBJPEG
#if __has_include(<jpeglib.h>)
		ss << "  - libjpeg-turbo (VC_LIBJPEG)      : OK (headers found)\n";
#else
		ss << "  - libjpeg-turbo (VC_LIBJPEG)      : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_STB
#if __has_include(<stb_image.h>)
		ss << "  - stb (VC_STB)                    : OK (headers found)\n";
#else
		ss << "  - stb (VC_STB)                    : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_NLOHMANN_JSON
#if __has_include(<nlohmann/json.hpp>)
		ss << "  - nlohmann/json (VC_NLOHMANN_JSON): OK (headers found)\n";
#else
		ss << "  - nlohmann/json (VC_NLOHMANN_JSON): MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_YYJSON
#if __has_include(<yyjson.h>)
		ss << "  - yyjson (VC_YYJSON)              : OK (headers found)\n";
#else
		ss << "  - yyjson (VC_YYJSON)              : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_PUGIXML
#if __has_include(<pugixml.hpp>)
		ss << "  - pugixml (VC_PUGIXML)            : OK (headers found)\n";
#else
		ss << "  - pugixml (VC_PUGIXML)            : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_CAPSTONE
#if __has_include(<capstone/capstone.h>)
		ss << "  - Capstone (VC_CAPSTONE)          : OK (headers found)\n";
#else
		ss << "  - Capstone (VC_CAPSTONE)          : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_POCKETFFT
#if __has_include(<pocketfft_hdronly.h>)
		ss << "  - pocketfft (VC_POCKETFFT)        : OK (headers found)\n";
#else
		ss << "  - pocketfft (VC_POCKETFFT)        : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_KISSFFT
#if __has_include(<kiss_fft.h>)
		ss << "  - KissFFT (VC_KISSFFT)            : OK (headers found)\n";
#else
		ss << "  - KissFFT (VC_KISSFFT)            : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_SPECTRA
#if __has_include(<Spectra/SymEigsSolver.h>)
		ss << "  - Spectra (VC_SPECTRA)            : OK (headers found)\n";
#else
		ss << "  - Spectra (VC_SPECTRA)            : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_GLM
#if __has_include(<glm/glm.hpp>)
		ss << "  - GLM (VC_GLM)                    : OK (headers found)\n";
#else
		ss << "  - GLM (VC_GLM)                    : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_NANOMODBUS
#if __has_include(<nanomodbus.h>)
		ss << "  - nanoMODBUS (VC_NANOMODBUS)      : OK (headers found)\n";
#else
		ss << "  - nanoMODBUS (VC_NANOMODBUS)      : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_CURL
#if __has_include(<curl/curl.h>)
		ss << "  - libcurl (VC_CURL)               : OK (headers found)\n";
#else
		ss << "  - libcurl (VC_CURL)               : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_FMT
#if __has_include(<fmt/core.h>)
		ss << "  - fmt (VC_FMT)                    : OK (headers found)\n";
#else
		ss << "  - fmt (VC_FMT)                    : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_SPDLOG
#if __has_include(<spdlog/spdlog.h>)
		ss << "  - spdlog (VC_SPDLOG)              : OK (headers found)\n";
#else
		ss << "  - spdlog (VC_SPDLOG)              : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_TASKFLOW
#if __has_include(<taskflow/taskflow.hpp>)
		ss << "  - Taskflow (VC_TASKFLOW)          : OK (headers found)\n";
#else
		ss << "  - Taskflow (VC_TASKFLOW)          : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_ONETBB
#if __has_include(<oneapi/tbb.h>)
		ss << "  - oneTBB (VC_TBB)                 : OK (headers found)\n";
#else
		ss << "  - oneTBB (VC_TBB)                 : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_ABSEIL
#if __has_include(<absl/strings/string_view.h>)
		ss << "  - Abseil (VC_ABSEIL)              : OK (headers found)\n";
#else
		ss << "  - Abseil (VC_ABSEIL)              : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_MIMALLOC
#if __has_include(<mimalloc.h>)
		ss << "  - mimalloc (VC_MIMALLOC)          : OK (headers found)\n";
#else
		ss << "  - mimalloc (VC_MIMALLOC)          : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_CLI11
#if __has_include(<CLI/CLI.hpp>)
		ss << "  - CLI11 (VC_CLI11)                : OK (headers found)\n";
#else
		ss << "  - CLI11 (VC_CLI11)                : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_DOCTEST
#if __has_include(<doctest/doctest.h>)
		ss << "  - doctest (VC_DOCTEST)            : OK (headers found)\n";
#else
		ss << "  - doctest (VC_DOCTEST)            : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_NANOBENCH
#if __has_include(<nanobench.h>)
		ss << "  - nanobench (VC_NANOBENCH)        : OK (headers found)\n";
#else
		ss << "  - nanobench (VC_NANOBENCH)        : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_LLAMA_CPP
#if __has_include(<llama.h>)
		ss << "  - llama.cpp (VC_LLAMA_CPP)        : OK (headers found)\n";
#else
		ss << "  - llama.cpp (VC_LLAMA_CPP)        : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_WHISPER_CPP
#if __has_include(<whisper.h>)
		ss << "  - whisper.cpp (VC_WHISPER_CPP)    : OK (headers found)\n";
#else
		ss << "  - whisper.cpp (VC_WHISPER_CPP)    : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_ONNXRUNTIME
#if __has_include(<onnxruntime_cxx_api.h>)
		ss << "  - ONNX Runtime (VC_ONNXRUNTIME)   : OK (headers found)\n";
#else
		ss << "  - ONNX Runtime (VC_ONNXRUNTIME)   : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_OPENCV
#if __has_include(<opencv2/core.hpp>)
		ss << "  - OpenCV (VC_OPENCV)              : OK (headers found)\n";
#else
		ss << "  - OpenCV (VC_OPENCV)              : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_HNSWLIB
#if __has_include(<hnswlib/hnswlib.h>)
		ss << "  - hnswlib (VC_HNSWLIB)            : OK (headers found)\n";
#else
		ss << "  - hnswlib (VC_HNSWLIB)            : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_USEARCH
#if __has_include(<usearch/index_dense.hpp>)
		ss << "  - USearch (VC_USEARCH)            : OK (headers found)\n";
#else
		ss << "  - USearch (VC_USEARCH)            : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_MLPACK
#if __has_include(<mlpack.hpp>) && __has_include(<armadillo>) && __has_include(<ensmallen.hpp>)
		ss << "  - mlpack (VC_MLPACK)              : OK (headers found)\n";
#else
		ss << "  - mlpack (VC_MLPACK)              : MISSING HEADERS (mlpack/armadillo/ensmallen)\n";
#endif
#endif
#ifdef APP_WITH_DUCKDB
#if __has_include(<duckdb.hpp>)
		ss << "  - DuckDB (VC_DUCKDB)              : OK (headers found)\n";
#else
		ss << "  - DuckDB (VC_DUCKDB)              : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_LMDB
#if __has_include(<lmdb.h>)
		ss << "  - LMDB (VC_LMDB)                  : OK (headers found)\n";
#else
		ss << "  - LMDB (VC_LMDB)                  : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_ROCKSDB
#if __has_include(<rocksdb/db.h>)
		ss << "  - RocksDB (VC_ROCKSDB)            : OK (headers found)\n";
#else
		ss << "  - RocksDB (VC_ROCKSDB)            : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_PROTOBUF
#if __has_include(<google/protobuf/message.h>)
		ss << "  - Protobuf (VC_PROTOBUF)          : OK (headers found)\n";
#else
		ss << "  - Protobuf (VC_PROTOBUF)          : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_FLATBUFFERS
#if __has_include(<flatbuffers/flatbuffers.h>)
		ss << "  - FlatBuffers (VC_FLATBUFFERS)    : OK (headers found)\n";
#else
		ss << "  - FlatBuffers (VC_FLATBUFFERS)    : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_TOMLPLUSPLUS
#if __has_include(<toml++/toml.hpp>)
		ss << "  - toml++ (VC_TOMLPP)              : OK (headers found)\n";
#else
		ss << "  - toml++ (VC_TOMLPP)              : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_YAML_CPP
#if __has_include(<yaml-cpp/yaml.h>)
		ss << "  - yaml-cpp (VC_YAML_CPP)          : OK (headers found)\n";
#else
		ss << "  - yaml-cpp (VC_YAML_CPP)          : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_CPP_HTTPLIB
#if __has_include(<httplib.h>)
		ss << "  - cpp-httplib (VC_CPP_HTTPLIB)    : OK (headers found)\n";
#else
		ss << "  - cpp-httplib (VC_CPP_HTTPLIB)    : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_GRPC
#ifdef APP_USE_GRPC_BRIDGE
		ss << "  - gRPC (VC_GRPC)                  : OK (isolated via GrpcBridge.dll)\n";
#elif __has_include(<grpcpp/grpcpp.h>)
		ss << "  - gRPC (VC_GRPC)                  : OK (headers found)\n";
#else
		ss << "  - gRPC (VC_GRPC)                  : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_NNG
#if __has_include(<nng/nng.h>)
		ss << "  - NNG (VC_NNG)                    : OK (headers found)\n";
#else
		ss << "  - NNG (VC_NNG)                    : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_ZEROMQ
#if __has_include(<zmq.hpp>)
		ss << "  - ZeroMQ (VC_ZEROMQ)              : OK (headers found)\n";
#else
		ss << "  - ZeroMQ (VC_ZEROMQ)              : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_IXWEBSOCKET
#if __has_include(<ixwebsocket/IXWebSocket.h>)
		ss << "  - IXWebSocket (VC_IXWEBSOCKET)    : OK (headers found)\n";
#else
		ss << "  - IXWebSocket (VC_IXWEBSOCKET)    : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_PAHO_MQTT
#if __has_include(<mqtt/async_client.h>)
		ss << "  - Paho MQTT (VC_PAHO_MQTT)        : OK (headers found)\n";
#else
		ss << "  - Paho MQTT (VC_PAHO_MQTT)        : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_IMGUI
#if __has_include(<imgui.h>)
		ss << "  - Dear ImGui (VC_IMGUI)           : OK (headers found)\n";
#else
		ss << "  - Dear ImGui (VC_IMGUI)           : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_SDL3
#if __has_include(<SDL3/SDL.h>)
		ss << "  - SDL3 (VC_SDL3)                  : OK (headers found)\n";
#else
		ss << "  - SDL3 (VC_SDL3)                  : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_GLEW
#if __has_include(<GL/glew.h>)
		ss << "  - GLEW (VC_GLEW)                  : OK (headers found)\n";
#else
		ss << "  - GLEW (VC_GLEW)                  : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_FREEGLUT
#if __has_include(<GL/freeglut.h>)
		ss << "  - FreeGLUT (VC_FREEGLUT)          : OK (headers found)\n";
#else
		ss << "  - FreeGLUT (VC_FREEGLUT)          : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_GLFW
#if __has_include(<GLFW/glfw3.h>)
		ss << "  - GLFW (VC_GLFW)                  : OK (headers found)\n";
#else
		ss << "  - GLFW (VC_GLFW)                  : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_OPENCASCADE
#if __has_include(<BRepPrimAPI_MakeBox.hxx>)
		ss << "  - OpenCASCADE (VC_OPENCASCADE)    : OK (headers found)\n";
#else
		ss << "  - OpenCASCADE (VC_OPENCASCADE)    : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_CGAL
#if __has_include(<CGAL/Exact_predicates_inexact_constructions_kernel.h>)
		ss << "  - CGAL (VC_CGAL)                  : OK (headers found)\n";
#else
		ss << "  - CGAL (VC_CGAL)                  : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_ASSIMP
#if __has_include(<assimp/Importer.hpp>)
		ss << "  - Assimp (VC_ASSIMP)              : OK (headers found)\n";
#else
		ss << "  - Assimp (VC_ASSIMP)              : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_JOLT
#if __has_include(<Jolt/Jolt.h>)
		ss << "  - Jolt Physics (VC_JOLT)          : OK (headers found)\n";
#else
		ss << "  - Jolt Physics (VC_JOLT)          : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_CERES
#if __has_include(<ceres/ceres.h>)
		ss << "  - Ceres Solver (VC_CERES)         : OK (headers found)\n";
#else
		ss << "  - Ceres Solver (VC_CERES)         : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_NLOPT
#if __has_include(<nlopt.hpp>)
		ss << "  - NLopt (VC_NLOPT)                : OK (headers found)\n";
#else
		ss << "  - NLopt (VC_NLOPT)                : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_HDF5
#if __has_include(<highfive/H5File.hpp>)
		ss << "  - HDF5+HighFive (VC_HDF5)         : OK (headers found)\n";
#else
		ss << "  - HDF5+HighFive (VC_HDF5)         : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_FFMPEG
#if __has_include(<libavcodec/avcodec.h>)
		ss << "  - FFmpeg (VC_FFMPEG)              : OK (headers found)\n";
#else
		ss << "  - FFmpeg (VC_FFMPEG)              : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_MINIAUDIO
#if __has_include(<miniaudio.h>)
		ss << "  - miniaudio (VC_MINIAUDIO)        : OK (headers found)\n";
#else
		ss << "  - miniaudio (VC_MINIAUDIO)        : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_BLEND2D
#if __has_include(<blend2d.h>)
		ss << "  - Blend2D (VC_BLEND2D)            : OK (headers found)\n";
#else
		ss << "  - Blend2D (VC_BLEND2D)            : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_SKIA
#if __has_include(<core/SkCanvas.h>)
		ss << "  - Skia (VC_SKIA)                  : OK (headers found)\n";
#else
		ss << "  - Skia (VC_SKIA)                  : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_WASMTIME
#if __has_include(<wasmtime.h>)
		ss << "  - Wasmtime (VC_WASMTIME)          : OK (headers found)\n";
#else
		ss << "  - Wasmtime (VC_WASMTIME)          : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_TREESITTER
#if __has_include(<tree_sitter/api.h>)
		ss << "  - Tree-sitter (VC_TREESITTER)     : OK (headers found)\n";
#else
		ss << "  - Tree-sitter (VC_TREESITTER)     : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_ASMJIT
#if __has_include(<asmjit/asmjit.h>)
		ss << "  - AsmJit (VC_ASMJIT)              : OK (headers found)\n";
#else
		ss << "  - AsmJit (VC_ASMJIT)              : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_YARA
#if __has_include(<yara.h>)
		ss << "  - YARA (VC_YARA)                  : OK (headers found)\n";
#else
		ss << "  - YARA (VC_YARA)                  : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_LLVM
#if __has_include(<llvm/IR/Module.h>)
		ss << "  - LLVM (VC_LLVM)                  : OK (headers found)\n";
#else
		ss << "  - LLVM (VC_LLVM)                  : MISSING HEADERS\n";
#endif
#endif
#ifdef APP_WITH_PLOTVIEW
		ss << "  - PlotView (2D Time Plot)         : ENABLED\n";
#endif
#ifdef APP_WITH_GRAPH2D
		ss << "  - GraphPanel (2D XY Plot)         : ENABLED\n";
#endif
#ifdef APP_WITH_TRENDCHART
		ss << "  - TrendChart (Live Multi-Series)  : ENABLED\n";
#endif
#ifdef APP_WITH_ERROR_REPORT
		ss << "  - ErrorReport Dialog              : ENABLED\n";
#endif
#ifdef APP_WITH_ROTATING_LOG
		ss << "  - RotatingLog                     : ENABLED\n";
#endif
#ifdef APP_WITH_CLI_PARSER
		ss << "  - CLI Parser                      : ENABLED\n";
#endif
#ifdef APP_WITH_CHECKSUMS
		ss << "  - Checksums & FileTools           : ENABLED\n";
#endif
#ifdef APP_WITH_OFFLINE_LICENSE
		ss << "  - Offline License (Ed25519)       : ENABLED\n";
#endif
#ifdef APP_WITH_SINGLE_INSTANCE
		ss << "  - SingleInstance Guard            : ENABLED\n";
#endif
#ifdef APP_WITH_CRASH_HANDLER
		ss << "  - Crash Minidump Handler          : ENABLED\n";
#endif
#ifdef APP_WITH_RECENT_FILES
		ss << "  - Recent Files (MRU)              : ENABLED\n";
#endif
		return ss.str();
	}

} // namespace ModuleDemos
)CPP";
		}

		std::string buildSrcDemoAppCpp(const ProjectConfig& cfg) {
			return R"CPP(/*
 * Generated by wxAppCreator - companion non-strict demo application (src_demo/LibsDemoApp.cpp).
 * Builds even when optional third-party libraries are not yet installed, showing which libraries
 * are found and providing sample code you can copy into your main application in src/.
 */

#define LIBS_DEMO_STANDALONE 1
#include "ModuleDemos.h"
#include "ModuleShowcaseTabs.h"

#include <wx/app.h>
#include <wx/button.h>
#include <wx/clipbrd.h>
#include <wx/dataobj.h>
#include <wx/font.h>
#include <wx/frame.h>
#include <wx/notebook.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

class LibsDemoFrame : public wxFrame {
public:
	LibsDemoFrame()
		: wxFrame(nullptr, wxID_ANY, ")CPP" + cfg.appName + R"CPP( - libsDemo (Non-Strict Library & Module Sandbox)",
		          wxDefaultPosition, wxSize(900, 620)) {
		auto* rootPanel = new wxPanel(this);
		auto* rootSizer = new wxBoxSizer(wxVERTICAL);

		auto* title = new wxStaticText(rootPanel, wxID_ANY,
			"Companion Demo Project (src_demo/) - Interactive tabs for all selected modules & libraries.");
		title->SetFont(title->GetFont().Bold());
		rootSizer->Add(title, 0, wxALL, 10);

		auto* book = new wxNotebook(rootPanel, wxID_ANY);

		// Tab 0: Status Report
		auto* statusPanel = new wxPanel(book);
		auto* statusSizer = new wxBoxSizer(wxVERTICAL);
		reportCtrl_ = new wxTextCtrl(statusPanel, wxID_ANY, wxString::FromUTF8(ModuleDemos::BuildReport()),
			wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY | wxHSCROLL);
		reportCtrl_->SetFont(wxFont(10, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL));
		statusSizer->Add(reportCtrl_, 1, wxEXPAND | wxALL, 8);
		auto* btnRow = new wxBoxSizer(wxHORIZONTAL);
		auto* refreshBtn = new wxButton(statusPanel, wxID_ANY, "Refresh Report");
		auto* copyBtn = new wxButton(statusPanel, wxID_ANY, "Copy Report");
		btnRow->Add(refreshBtn, 0, wxRIGHT, 8);
		btnRow->Add(copyBtn, 0);
		statusSizer->Add(btnRow, 0, wxLEFT | wxRIGHT | wxBOTTOM, 8);
		statusPanel->SetSizer(statusSizer);
		book->AddPage(statusPanel, "Status Report", true);

		// Interactive module/library tabs
		ModuleShowcase::PopulateTabs(book);

		rootSizer->Add(book, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

		auto* bottomRow = new wxBoxSizer(wxHORIZONTAL);
		bottomRow->AddStretchSpacer(1);
		auto* closeBtn = new wxButton(rootPanel, wxID_EXIT, "Close");
		bottomRow->Add(closeBtn, 0);
		rootSizer->Add(bottomRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

		rootPanel->SetSizer(rootSizer);
		Centre();

		refreshBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
			reportCtrl_->SetValue(wxString::FromUTF8(ModuleDemos::BuildReport()));
		});
		copyBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
			if (wxTheClipboard->Open()) {
				wxTheClipboard->SetData(new wxTextDataObject(reportCtrl_->GetValue()));
				wxTheClipboard->Close();
			}
		});
		closeBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); });
	}

private:
	wxTextCtrl* reportCtrl_ = nullptr;
};

class LibsDemoApp : public wxApp {
public:
	bool OnInit() override {
#ifdef SHOWCASE_HAS_CADMEDIA_PANEL
		if (ModuleShowcase::CadPhysicsMediaUI::maybeRunGlMirrorFromArgs(argc, argv)) {
			return false;
		}
#endif
		auto* frame = new LibsDemoFrame();
		frame->Show(true);
		return true;
	}
};

wxIMPLEMENT_APP(LibsDemoApp);
)CPP";
		}

		std::string buildGeneratedDependenciesH(const Catalog& catalog, const Resolution& res) {
			std::ostringstream ss;
			ss << "#pragma once\n\nnamespace GeneratedDeps {\n"
			   << "\tstruct Entry {\n"
			   << "\t\tconst char* id;\n"
			   << "\t\tconst char* name;\n"
			   << "\t\tconst char* url;\n"
			   << "\t\tconst char* version;\n"
			   << "\t\tconst char* license;\n"
			   << "\t\tconst char* usedFor;\n"
			   << "\t};\n"
			   << "\tinline constexpr Entry kList[] = {\n";
			for (const auto& libId : res.libraries) {
				const Library* lib = catalog.library(libId);
				if (!lib) continue;
				ss << "\t\t{ \"" << escapeCppString(lib->id) << "\", \""
				   << escapeCppString(lib->name) << "\", \""
				   << escapeCppString(lib->url) << "\", \""
				   << escapeCppString(lib->version) << "\", \""
				   << escapeCppString(lib->license) << "\", \""
				   << escapeCppString("enabled by selected modules") << "\" },\n";
			}
			ss << "\t};\n}\n";
			return ss.str();
		}

		std::string buildModuleShowcaseTabsH() {
			return R"CPP(#pragma once

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <windows.h>
#endif

#include <cmath>
#include <filesystem>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include <wx/button.h>
#include <wx/dcclient.h>
#include <wx/notebook.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/slider.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/utils.h>

#if !defined(LIBS_DEMO_STANDALONE) && __has_include("Theme.h")
#include "Theme.h"
#define SHOWCASE_HAS_THEME 1
#endif
#if __has_include("HashUtils.h")
#include "HashUtils.h"
#define SHOWCASE_HAS_HASH 1
#endif
#if __has_include("Json.h")
#include "Json.h"
#define SHOWCASE_HAS_JSON 1
#endif
#if defined(APP_WITH_SQLITE3MC) && __has_include("sqlite3mc.h")
#include "sqlite3mc.h"
#define SHOWCASE_HAS_SQLITE 1
#elif defined(APP_WITH_SQLITE_PLAIN) && __has_include(<sqlite3.h>)
#include <sqlite3.h>
#define SHOWCASE_HAS_SQLITE 1
#endif
#if defined(APP_WITH_VAULT) && __has_include(<sodium.h>)
#include <sodium.h>
#define SHOWCASE_HAS_SODIUM 1
#endif
#if defined(APP_WITH_PDF) && __has_include(<podofo/podofo.h>)
#include <podofo/podofo.h>
#define SHOWCASE_HAS_PODOFO 1
#endif
#if defined(APP_WITH_LUA) && __has_include(<lua.hpp>)
#include <lua.hpp>
#define SHOWCASE_HAS_LUA 1
#endif
#if defined(APP_WITH_SERIAL) && __has_include(<serial/serial.h>)
#include <serial/serial.h>
#define SHOWCASE_HAS_SERIAL 1
#endif
#if defined(APP_WITH_LIBUSB) && __has_include(<libusb.h>)
#include <libusb.h>
#define SHOWCASE_HAS_LIBUSB 1
#endif
#if defined(APP_WITH_BOOST) && __has_include(<boost/version.hpp>)
#include <boost/version.hpp>
#define SHOWCASE_HAS_BOOST 1
#if (!defined(_WIN32) || !defined(_WINSOCKAPI_) || defined(_WINSOCK2API_)) && __has_include(<boost/asio.hpp>)
#include <boost/asio.hpp>
#define SHOWCASE_HAS_BOOST_ASIO 1
#endif
#endif
#if !defined(LIBS_DEMO_STANDALONE) && defined(APP_WITH_GRAPH2D) && __has_include("GraphPanel.h")
#include "GraphPanel.h"
#define SHOWCASE_HAS_GRAPH2D 1
#endif
#if defined(APP_WITH_WXGRAPH) && __has_include(<wxGraph/GraphViewPanel.h>)
#include <wxGraph/GraphViewPanel.h>
#include <wxGraph/TrendChart.h>
#include <wx/frame.h>
#include <wx/splitter.h>
#include <wx/timer.h>
#define SHOWCASE_HAS_WXGRAPH 1
#if __has_include("LiveTrendShowcasePanel.h")
#include "LiveTrendShowcasePanel.h"
#define SHOWCASE_HAS_LIVE_TREND_PANEL 1
#endif
#endif
#if (defined(APP_WITH_OPENXLSX) || defined(APP_WITH_LIBXLS)) && __has_include("ExcelShowcasePanel.h")
#include "ExcelShowcasePanel.h"
#define SHOWCASE_HAS_EXCEL_PANEL 1
#endif
#if (defined(APP_WITH_MUPARSER) || defined(APP_WITH_EXPRTK) || defined(APP_WITH_EIGEN) || defined(APP_WITH_POCKETFFT) || defined(APP_WITH_KISSFFT) || defined(APP_WITH_SPECTRA) || defined(APP_WITH_GLM)) && __has_include("MathShowcasePanel.h")
#include "MathShowcasePanel.h"
#define SHOWCASE_HAS_MATH_PANEL 1
#endif
#if defined(APP_WITH_BOOST) && __has_include("BoostShowcasePanel.h")
#include "BoostShowcasePanel.h"
#define SHOWCASE_HAS_BOOST_PANEL 1
#endif
#if (defined(APP_WITH_ZLIB) || defined(APP_WITH_ZSTD) || defined(APP_WITH_MINIZIP) || defined(APP_WITH_BIT7Z) || defined(APP_WITH_NLOHMANN_JSON) || defined(APP_WITH_YYJSON) || defined(APP_WITH_PUGIXML) || defined(APP_WITH_FMT) || defined(APP_WITH_SPDLOG)) && __has_include("ArchivesFormatsShowcasePanel.h")
#include "ArchivesFormatsShowcasePanel.h"
#define SHOWCASE_HAS_ARCHIVES_PANEL 1
#endif
#if (defined(APP_WITH_LIBPNG) || defined(APP_WITH_LIBJPEG) || defined(APP_WITH_STB) || defined(APP_WITH_FREETYPE)) && __has_include("ImagingShowcasePanel.h")
#include "ImagingShowcasePanel.h"
#define SHOWCASE_HAS_IMAGING_PANEL 1
#endif
#if (defined(APP_WITH_CAPSTONE) || defined(APP_WITH_NANOMODBUS) || defined(APP_WITH_CURL)) && __has_include("DisasmProtocolsShowcasePanel.h")
#include "DisasmProtocolsShowcasePanel.h"
#define SHOWCASE_HAS_DISASM_PANEL 1
#endif
#if (defined(APP_WITH_LLAMA_CPP) || defined(APP_WITH_WHISPER_CPP) || defined(APP_WITH_ONNXRUNTIME) || defined(APP_WITH_OPENCV) || defined(APP_WITH_HNSWLIB) || defined(APP_WITH_USEARCH) || defined(APP_WITH_MLPACK)) && __has_include("AiMlShowcasePanel.h")
#include "AiMlShowcasePanel.h"
#define SHOWCASE_HAS_AIML_PANEL 1
#endif
#if (defined(APP_WITH_OPENCV) || defined(APP_WITH_TESSERACT)) && __has_include("OpenCvShowcasePanel.h")
#include "OpenCvShowcasePanel.h"
#define SHOWCASE_HAS_OPENCV_PANEL 1
#endif
#if (defined(APP_WITH_DUCKDB) || defined(APP_WITH_LMDB) || defined(APP_WITH_ROCKSDB) || defined(APP_WITH_PROTOBUF) || defined(APP_WITH_FLATBUFFERS) || defined(APP_WITH_TOMLPLUSPLUS) || defined(APP_WITH_YAML_CPP)) && __has_include("DataDbShowcasePanel.h")
#include "DataDbShowcasePanel.h"
#define SHOWCASE_HAS_DATADB_PANEL 1
#endif
#if (defined(APP_WITH_CPP_HTTPLIB) || defined(APP_WITH_NNG) || defined(APP_WITH_ZEROMQ) || defined(APP_WITH_IXWEBSOCKET) || defined(APP_WITH_PAHO_MQTT) || defined(APP_WITH_GRPC)) && __has_include("NetIpcShowcasePanel.h")
#include "NetIpcShowcasePanel.h"
#define SHOWCASE_HAS_NETIPC_PANEL 1
#endif
#if (defined(APP_WITH_TASKFLOW) || defined(APP_WITH_ONETBB) || defined(APP_WITH_ABSEIL) || defined(APP_WITH_MIMALLOC) || defined(APP_WITH_CLI11) || defined(APP_WITH_DOCTEST) || defined(APP_WITH_NANOBENCH) || defined(APP_WITH_WASMTIME) || defined(APP_WITH_TREESITTER) || defined(APP_WITH_ASMJIT) || defined(APP_WITH_YARA) || defined(APP_WITH_LLVM)) && __has_include("SystemsPerfShowcasePanel.h")
#include "SystemsPerfShowcasePanel.h"
#define SHOWCASE_HAS_SYSPERF_PANEL 1
#endif
#if (defined(APP_WITH_SDL3) || defined(APP_WITH_IMGUI) || defined(APP_WITH_BLEND2D) || defined(APP_WITH_SKIA) || defined(APP_WITH_ASSIMP) || defined(APP_WITH_JOLT) || defined(APP_WITH_CERES) || defined(APP_WITH_NLOPT) || defined(APP_WITH_OPENCASCADE) || defined(APP_WITH_CGAL) || defined(APP_WITH_HDF5) || defined(APP_WITH_FFMPEG) || defined(APP_WITH_MINIAUDIO) || defined(APP_WITH_GLEW) || defined(APP_WITH_FREEGLUT) || defined(APP_WITH_GLFW)) && __has_include("CadPhysicsMediaShowcasePanel.h")
#include "CadPhysicsMediaShowcasePanel.h"
#define SHOWCASE_HAS_CADMEDIA_PANEL 1
#endif

#if defined(APP_WITH_LIBJPEG) && !defined(WXUSINGDLL) && defined(_MSC_VER) && __has_include(<jpeglib.h>)
#include <cstdio>
#include <cstring>
#include <jpeglib.h>
// wxtiff static builds call IJG v9's jpeg_std_huff_table(); libjpeg-turbo omits this symbol when overriding wxjpeg.
extern "C" JHUFF_TBL* jpeg_std_huff_table(j_common_ptr cinfo, boolean isDC, int tblno) {
	static const UINT8 bits_dc_luminance[17] = { 0, 0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0 };
	static const UINT8 val_dc_luminance[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
	static const UINT8 bits_dc_chrominance[17] = { 0, 0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0 };
	static const UINT8 val_dc_chrominance[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
	static const UINT8 bits_ac_luminance[17] = { 0, 0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 0x7d };
	static const UINT8 val_ac_luminance[] = {
		0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07,
		0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xa1, 0x08, 0x23, 0x42, 0xb1, 0xc1, 0x15, 0x52, 0xd1, 0xf0,
		0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0a, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x25, 0x26, 0x27, 0x28,
		0x29, 0x2a, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49,
		0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
		0x6a, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89,
		0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7,
		0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3, 0xc4, 0xc5,
		0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda, 0xe1, 0xe2,
		0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf1, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8,
		0xf9, 0xfa
	};
	static const UINT8 bits_ac_chrominance[17] = { 0, 0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 0x77 };
	static const UINT8 val_ac_chrominance[] = {
		0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71,
		0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91, 0xa1, 0xb1, 0xc1, 0x09, 0x23, 0x33, 0x52, 0xf0,
		0x15, 0x62, 0x72, 0xd1, 0x0a, 0x16, 0x24, 0x34, 0xe1, 0x25, 0xf1, 0x17, 0x18, 0x19, 0x1a, 0x26,
		0x27, 0x28, 0x29, 0x2a, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48,
		0x49, 0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68,
		0x69, 0x6a, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87,
		0x88, 0x89, 0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0xa2, 0xa3, 0xa4, 0xa5,
		0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3,
		0xc4, 0xc5, 0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda,
		0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8,
		0xf9, 0xfa
	};
	if (!cinfo || tblno < 0 || tblno > 1) return nullptr;
	JHUFF_TBL** htblptr = cinfo->is_decompressor
		? (isDC ? reinterpret_cast<j_decompress_ptr>(cinfo)->dc_huff_tbl_ptrs : reinterpret_cast<j_decompress_ptr>(cinfo)->ac_huff_tbl_ptrs)
		: (isDC ? reinterpret_cast<j_compress_ptr>(cinfo)->dc_huff_tbl_ptrs : reinterpret_cast<j_compress_ptr>(cinfo)->ac_huff_tbl_ptrs);
	const UINT8* bits = nullptr;
	const UINT8* val = nullptr;
	if (tblno == 0) {
		bits = isDC ? bits_dc_luminance : bits_ac_luminance;
		val = isDC ? val_dc_luminance : val_ac_luminance;
	} else {
		bits = isDC ? bits_dc_chrominance : bits_ac_chrominance;
		val = isDC ? val_dc_chrominance : val_ac_chrominance;
	}
	if (!htblptr[tblno]) htblptr[tblno] = jpeg_alloc_huff_table(cinfo);
	JHUFF_TBL* htbl = htblptr[tblno];
	std::memcpy(htbl->bits, bits, sizeof(htbl->bits));
	size_t nsymbols = 0;
	for (int len = 1; len <= 16; ++len) nsymbols += bits[len];
	if (nsymbols > sizeof(htbl->huffval)) nsymbols = sizeof(htbl->huffval);
	if (nsymbols > 0) std::memcpy(htbl->huffval, val, nsymbols);
	htbl->sent_table = FALSE;
	return htbl;
}
#endif

namespace ModuleShowcase {

inline wxColour accentOrDefault() {
#ifdef SHOWCASE_HAS_THEME
	return Theme::accent();
#else
	return wxColour(31, 111, 209);
#endif
}

inline void PopulateTabs(wxNotebook* book) {
	if (!book) return;
	const wxFont mono(10, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);

	// 1. SQLite / SQLite3MC / libsodium tab
#if defined(APP_WITH_SQLITE_PLAIN) || defined(APP_WITH_SQLITE3MC) || defined(APP_WITH_VAULT)
	{
		auto* p = new wxPanel(book);
		auto* s = new wxBoxSizer(wxVERTICAL);
		auto* hdr = new wxStaticText(p, wxID_ANY, "SQLite / Encrypted DB & libsodium Demo");
		hdr->SetFont(hdr->GetFont().Bold());
		s->Add(hdr, 0, wxALL, 8);
		auto* sqlIn = new wxTextCtrl(p, wxID_ANY, "SELECT sqlite_version() AS version, 6 * 7 AS answer;");
		sqlIn->SetFont(mono);
		s->Add(sqlIn, 0, wxEXPAND | wxLEFT | wxRIGHT, 8);
		auto* runBtn = new wxButton(p, wxID_ANY, "Run In-Memory SQL Query");
		s->Add(runBtn, 0, wxALL, 8);
		auto* out = new wxTextCtrl(p, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
		out->SetFont(mono);
		s->Add(out, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
		runBtn->Bind(wxEVT_BUTTON, [sqlIn, out](wxCommandEvent&) {
			std::ostringstream ss;
#ifdef SHOWCASE_HAS_SODIUM
			if (sodium_init() >= 0) ss << "libsodium: " << sodium_version_string() << "\n";
#endif
#ifdef SHOWCASE_HAS_SQLITE
			sqlite3* db = nullptr;
			if (sqlite3_open(":memory:", &db) == SQLITE_OK) {
				ss << "SQLite: " << sqlite3_libversion() << "\n";
				sqlite3_stmt* st = nullptr;
				const std::string q = sqlIn->GetValue().ToStdString();
				if (sqlite3_prepare_v2(db, q.c_str(), -1, &st, nullptr) == SQLITE_OK) {
					const int cols = sqlite3_column_count(st);
					while (sqlite3_step(st) == SQLITE_ROW) {
						for (int c = 0; c < cols; ++c) {
							const char* name = sqlite3_column_name(st, c);
							const unsigned char* val = sqlite3_column_text(st, c);
							ss << (c ? " | " : "") << (name ? name : "?") << " = " << (val ? reinterpret_cast<const char*>(val) : "NULL");
						}
						ss << "\n";
					}
					sqlite3_finalize(st);
				}
				else {
					ss << "SQL error: " << sqlite3_errmsg(db) << "\n";
				}
				sqlite3_close(db);
			}
#else
			ss << "SQLite headers not found in this build.\n";
#endif
			out->SetValue(wxString::FromUTF8(ss.str()));
		});
		p->SetSizer(s);
		book->AddPage(p, "Database");
	}
#endif

	// 2. PoDoFo PDF tab
#ifdef APP_WITH_PDF
	{
		auto* p = new wxPanel(book);
		auto* s = new wxBoxSizer(wxVERTICAL);
		auto* hdr = new wxStaticText(p, wxID_ANY, "PoDoFo PDF Generator Demo");
		hdr->SetFont(hdr->GetFont().Bold());
		s->Add(hdr, 0, wxALL, 8);
		auto* titleIn = new wxTextCtrl(p, wxID_ANY, "Hello from wxAppCreator + PoDoFo!");
		s->Add(titleIn, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
		auto* genBtn = new wxButton(p, wxID_ANY, "Generate Sample PDF & Open");
		s->Add(genBtn, 0, wxLEFT | wxRIGHT | wxBOTTOM, 8);
		auto* out = new wxTextCtrl(p, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
		s->Add(out, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
		genBtn->Bind(wxEVT_BUTTON, [titleIn, out](wxCommandEvent&) {
#ifdef SHOWCASE_HAS_PODOFO
			try {
				const auto path = std::filesystem::temp_directory_path() / "wxappcreator_demo.pdf";
				PoDoFo::PdfMemDocument doc;
				auto& page = doc.GetPages().CreatePage(PoDoFo::PdfPage::CreateStandardPageSize(PoDoFo::PdfPageSize::A4));
				PoDoFo::PdfPainter painter;
				painter.SetCanvas(page);
				auto* font = doc.GetFonts().SearchFont("Helvetica");
				if (font) {
					painter.TextState.SetFont(*font, 18.0);
					painter.DrawText(titleIn->GetValue().ToStdString(), 50.0, 760.0);
				}
				painter.FinishDrawing();
				doc.Save(path.string());
				out->SetValue("Saved PDF to: " + wxString::FromUTF8(path.string()));
				wxLaunchDefaultApplication(wxString::FromUTF8(path.string()));
			} catch (const std::exception& ex) {
				out->SetValue(wxString("PoDoFo error: ") + ex.what());
			}
#else
			out->SetValue("PoDoFo headers not found in this build.");
#endif
		});
		p->SetSizer(s);
		book->AddPage(p, "PDF");
	}
#endif

	// 3. Lua Scripting tab
#ifdef APP_WITH_LUA
	{
		auto* p = new wxPanel(book);
		auto* s = new wxBoxSizer(wxVERTICAL);
		auto* hdr = new wxStaticText(p, wxID_ANY, "Lua 5.4 Scripting Demo");
		hdr->SetFont(hdr->GetFont().Bold());
		s->Add(hdr, 0, wxALL, 8);
		auto* scriptIn = new wxTextCtrl(p, wxID_ANY,
			"local sum = 0\nfor i = 1, 10 do sum = sum + i end\nreturn 'Lua ' .. _VERSION .. ' -> sum(1..10) = ' .. sum",
			wxDefaultPosition, wxSize(-1, 100), wxTE_MULTILINE);
		scriptIn->SetFont(mono);
		s->Add(scriptIn, 0, wxEXPAND | wxLEFT | wxRIGHT, 8);
		auto* runBtn = new wxButton(p, wxID_ANY, "Run Lua Script");
		s->Add(runBtn, 0, wxALL, 8);
		auto* out = new wxTextCtrl(p, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
		out->SetFont(mono);
		s->Add(out, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
		runBtn->Bind(wxEVT_BUTTON, [scriptIn, out](wxCommandEvent&) {
#ifdef SHOWCASE_HAS_LUA
			lua_State* L = luaL_newstate();
			luaL_openlibs(L);
			const std::string code = scriptIn->GetValue().ToStdString();
			if (luaL_dostring(L, code.c_str()) != LUA_OK) {
				out->SetValue(wxString("Lua error: ") + lua_tostring(L, -1));
			} else if (lua_gettop(L) > 0 && lua_isstring(L, -1)) {
				out->SetValue(wxString("Result: ") + lua_tostring(L, -1));
			} else {
				out->SetValue("Executed OK (no return value).");
			}
			lua_close(L);
#else
			out->SetValue("Lua headers not found in this build.");
#endif
		});
		p->SetSizer(s);
		book->AddPage(p, "Lua");
	}
#endif

	// 4. Serial & libusb tab
#if defined(APP_WITH_SERIAL) || defined(APP_WITH_LIBUSB)
	{
		auto* p = new wxPanel(book);
		auto* s = new wxBoxSizer(wxVERTICAL);
		auto* hdr = new wxStaticText(p, wxID_ANY, "Hardware Discovery (Serial & USB)");
		hdr->SetFont(hdr->GetFont().Bold());
		s->Add(hdr, 0, wxALL, 8);
		auto* btnRow = new wxBoxSizer(wxHORIZONTAL);
		auto* scanSerialBtn = new wxButton(p, wxID_ANY, "Scan Serial Ports");
		auto* scanUsbBtn = new wxButton(p, wxID_ANY, "Scan USB Devices");
		btnRow->Add(scanSerialBtn, 0, wxRIGHT, 8);
		btnRow->Add(scanUsbBtn, 0);
		s->Add(btnRow, 0, wxLEFT | wxRIGHT | wxBOTTOM, 8);
		auto* out = new wxTextCtrl(p, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
		out->SetFont(mono);
		s->Add(out, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
		scanSerialBtn->Bind(wxEVT_BUTTON, [out](wxCommandEvent&) {
#ifdef SHOWCASE_HAS_SERIAL
			std::ostringstream ss;
			const auto ports = serial::list_ports();
			ss << "Found " << ports.size() << " serial port(s):\n";
			for (const auto& pi : ports) {
				ss << "  - " << pi.port << " | " << pi.description << " | " << pi.hardware_id << "\n";
			}
			out->SetValue(wxString::FromUTF8(ss.str()));
#else
			out->SetValue("Serial headers not found in this build.");
#endif
		});
		scanUsbBtn->Bind(wxEVT_BUTTON, [out](wxCommandEvent&) {
#ifdef SHOWCASE_HAS_LIBUSB
			std::ostringstream ss;
			libusb_context* ctx = nullptr;
			if (libusb_init(&ctx) == 0) {
				libusb_device** list = nullptr;
				const ssize_t cnt = libusb_get_device_list(ctx, &list);
				ss << "Found " << cnt << " USB device(s):\n";
				for (ssize_t i = 0; i < cnt; ++i) {
					libusb_device_descriptor desc{};
					if (libusb_get_device_descriptor(list[i], &desc) == 0) {
						ss << "  - VID:0x" << std::hex << desc.idVendor << " PID:0x" << desc.idProduct << std::dec << "\n";
					}
				}
				if (list) libusb_free_device_list(list, 1);
				libusb_exit(ctx);
			} else {
				ss << "libusb_init failed.\n";
			}
			out->SetValue(wxString::FromUTF8(ss.str()));
#else
			out->SetValue("libusb headers not found in this build.");
#endif
		});
		p->SetSizer(s);
		book->AddPage(p, "Serial / USB");
	}
#endif

	// 5. Boost Networking & Structured Demos tab
#ifdef APP_WITH_BOOST
	{
#ifdef SHOWCASE_HAS_BOOST_PANEL
		book->AddPage(new ModuleShowcase::BoostUI::BoostShowcasePanel(book, accentOrDefault(), mono), "Boost / Net");
#else
		auto* p = new wxPanel(book);
		auto* s = new wxBoxSizer(wxVERTICAL);
		auto* hdr = new wxStaticText(p, wxID_ANY, "Boost & Asio Networking Demo");
		hdr->SetFont(hdr->GetFont().Bold());
		s->Add(hdr, 0, wxALL, 8);
		auto* testBtn = new wxButton(p, wxID_ANY, "Run Boost.Asio Loopback Test");
		s->Add(testBtn, 0, wxLEFT | wxRIGHT | wxBOTTOM, 8);
		auto* out = new wxTextCtrl(p, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
		out->SetFont(mono);
		s->Add(out, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
		testBtn->Bind(wxEVT_BUTTON, [out](wxCommandEvent&) {
			std::ostringstream ss;
#ifdef SHOWCASE_HAS_BOOST
			ss << "Boost: " << BOOST_LIB_VERSION
			   << " (" << (BOOST_VERSION / 100000) << "." << ((BOOST_VERSION / 100) % 1000) << "." << (BOOST_VERSION % 100) << ")\n";
#ifdef SHOWCASE_HAS_BOOST_ASIO
			try {
				using boost::asio::ip::tcp;
				boost::asio::io_context io;
				tcp::acceptor acc(io, tcp::endpoint(boost::asio::ip::make_address("127.0.0.1"), 0));
				const unsigned short port = acc.local_endpoint().port();
				tcp::socket cli(io), srv(io);
				cli.connect(tcp::endpoint(boost::asio::ip::make_address("127.0.0.1"), port));
				acc.accept(srv);
				const char msg[] = "ping";
				boost::asio::write(cli, boost::asio::buffer(msg, 4));
				char buf[16] = {};
				const size_t n = srv.read_some(boost::asio::buffer(buf, sizeof(buf) - 1));
				ss << "Boost.Asio TCP loopback 127.0.0.1:" << port << " received (" << n << " bytes): " << buf << "\n";
			}
			catch (const std::exception& ex) {
				ss << "Boost.Asio error: " << ex.what() << "\n";
			}
#else
			ss << "Boost headers OK (define WIN32_LEAN_AND_MEAN to enable Boost.Asio loopback test).\n";
#endif
#else
			ss << "Boost headers not found in this build (check VC_BOOST).\n";
#endif
			out->SetValue(wxString::FromUTF8(ss.str()));
		});
		p->SetSizer(s);
		book->AddPage(p, "Boost / Net");
#endif
	}
#endif

	// 6. 2D Plot Demo tab (prefers wxGraph GraphViewPanel, falls back to GraphPanel or preview)
#if defined(APP_WITH_WXGRAPH) || defined(APP_WITH_PLOTVIEW) || defined(APP_WITH_GRAPH2D) || defined(APP_WITH_TRENDCHART) || defined(APP_WITH_TREND_CHART)
	{
		auto* p = new wxPanel(book);
		auto* s = new wxBoxSizer(wxVERTICAL);
#ifdef SHOWCASE_HAS_WXGRAPH
#ifdef SHOWCASE_HAS_THEME
		{
			auto pal = Theme::activeDark() ? WxGraph::defaultDarkPalette() : WxGraph::defaultLightPalette();
			pal.bg = Theme::surfaceBg(Theme::toneIndex(), Theme::activeDark());
			pal.paper = Theme::paperBg(Theme::toneIndex(), Theme::activeDark());
			pal.ink = Theme::inkFg(Theme::toneIndex(), Theme::activeDark());
			WxGraph::setPalette(pal);
		}
#endif
		auto* gv = new WxGraph::GraphViewPanel(p);
		auto* s1 = gv->addSeries("Channel A", "Voltage", "V", accentOrDefault());
		auto* s2 = gv->addSeries("Channel A", "Harmonic", "V", wxColour(22, 163, 74));
		auto* s3 = gv->addSeries("Channel B", "Current", "mA", wxColour(234, 122, 18));
		for (int i = 0; i <= 200; ++i) {
			const double x = i * 0.1;
			if (s1) s1->addValue(x, 12.0 * std::sin(x));
			if (s2) s2->addValue(x, 4.5 * std::cos(2.0 * x));
			if (s3) s3->addValue(x, 150.0 + 60.0 * std::sin(0.5 * x));
		}
		gv->seriesList()->entriesChanged();
		gv->refreshPlot();
		gv->canvas()->addThresholdBand({ false, WxGraph::PlotCanvas::Axis::Left, -6.0, 6.0, "Nominal Window [-6..6 V]", wxColour(22, 163, 74), 32, true });
		gv->canvas()->addRefLine({ false, WxGraph::PlotCanvas::Axis::Left, 10.0, "Peak Limit", wxColour(220, 38, 38), wxPENSTYLE_SHORT_DASH, 1, true });
		gv->setStatsVisible(true);
		gv->fitAll();
		s->Add(gv, 1, wxEXPAND | wxALL, 4);
#elif defined(SHOWCASE_HAS_GRAPH2D)
		auto* hdr = new wxStaticText(p, wxID_ANY, "GraphPanel (from graph2d_wx3.3.1) - Drag to pan, wheel to zoom");
		hdr->SetFont(hdr->GetFont().Bold());
		s->Add(hdr, 0, wxALL, 8);
		auto* gp = new GraphPanel(p, nullptr, {}, wxPoint(40, 30), 40);
		gp->thisPaintStyle = DRAW_PATH;
		gp->this_x_min = 0.0; gp->this_x_max = 12.56;
		gp->this_y_min = -1.5; gp->this_y_max = 1.5;
		gp->functions.push_back([](double x) { return std::sin(x); });
		gp->functionColors.push_back(accentOrDefault());
		gp->functions.push_back([](double x) { return 0.65 * std::cos(2.0 * x); });
		gp->functionColors.push_back(wxColour(22, 163, 74));
		s->Add(gp, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
#else
		auto* hdr = new wxStaticText(p, wxID_ANY, "2D Plot Preview (Accent-Styled Waveform)");
		hdr->SetFont(hdr->GetFont().Bold());
		s->Add(hdr, 0, wxALL, 8);
		auto* freqSlider = new wxSlider(p, wxID_ANY, 3, 1, 12, wxDefaultPosition, wxDefaultSize, wxSL_HORIZONTAL | wxSL_LABELS);
		s->Add(freqSlider, 0, wxEXPAND | wxLEFT | wxRIGHT, 8);
		auto* canvas = new wxPanel(p, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_SIMPLE);
		canvas->SetBackgroundStyle(wxBG_STYLE_PAINT);
		canvas->Bind(wxEVT_PAINT, [canvas, freqSlider](wxPaintEvent&) {
			wxPaintDC dc(canvas);
			const wxSize sz = canvas->GetClientSize();
			dc.SetBrush(*wxWHITE_BRUSH);
			dc.SetPen(*wxTRANSPARENT_PEN);
			dc.DrawRectangle(0, 0, sz.x, sz.y);
			if (sz.x < 10 || sz.y < 10) return;
			dc.SetPen(wxPen(wxColour(220, 220, 220), 1));
			dc.DrawLine(0, sz.y / 2, sz.x, sz.y / 2);
			dc.SetPen(wxPen(accentOrDefault(), 2));
			const double freq = static_cast<double>(freqSlider->GetValue());
			int prevX = 0, prevY = sz.y / 2;
			for (int x = 1; x < sz.x; ++x) {
				const double t = static_cast<double>(x) / sz.x * 6.2831853 * freq;
				const int y = static_cast<int>(sz.y * 0.5 - std::sin(t) * (sz.y * 0.38));
				dc.DrawLine(prevX, prevY, x, y);
				prevX = x; prevY = y;
			}
		});
		freqSlider->Bind(wxEVT_SLIDER, [canvas](wxCommandEvent&) { canvas->Refresh(); });
		s->Add(canvas, 1, wxEXPAND | wxALL, 8);
#endif
		p->SetSizer(s);
		book->AddPage(p, "2D Plot");
#ifdef SHOWCASE_HAS_WXGRAPH
#ifdef SHOWCASE_HAS_LIVE_TREND_PANEL
		book->AddPage(new ModuleShowcase::LiveTrendUI::LiveTrendShowcasePanel(book, accentOrDefault()), "Live Trend");
#else
		{
			auto* tp = new wxPanel(book);
			auto* ts = new wxBoxSizer(wxVERTICAL);
			ts->Add(new wxStaticText(tp, wxID_ANY, "wxGraph enabled (LiveTrendShowcasePanel.h not found)."), 0, wxALL, 8);
			tp->SetSizer(ts);
			book->AddPage(tp, "Live Trend");
		}
#endif
#endif
	}
#endif

	// 7. Crypto & JSON tab
#if defined(APP_WITH_JSON) || defined(APP_WITH_CHECKSUMS)
	{
		auto* p = new wxPanel(book);
		auto* s = new wxBoxSizer(wxVERTICAL);
		auto* hdr = new wxStaticText(p, wxID_ANY, "Crypto (SHA-256/512) & JSON Demo");
		hdr->SetFont(hdr->GetFont().Bold());
		s->Add(hdr, 0, wxALL, 8);
		auto* in = new wxTextCtrl(p, wxID_ANY, "Hello wxAppCreator!");
		s->Add(in, 0, wxEXPAND | wxLEFT | wxRIGHT, 8);
		auto* runBtn = new wxButton(p, wxID_ANY, "Compute Hashes & JSON Round-Trip");
		s->Add(runBtn, 0, wxALL, 8);
		auto* out = new wxTextCtrl(p, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
		out->SetFont(mono);
		s->Add(out, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
		runBtn->Bind(wxEVT_BUTTON, [in, out](wxCommandEvent&) {
			std::ostringstream ss;
			const std::string text = in->GetValue().ToStdString();
#ifdef SHOWCASE_HAS_HASH
			ss << "SHA-256: " << Utils::Hash::sha256Hex(text) << "\n";
			ss << "SHA-512: " << Utils::Hash::sha512Hex(text) << "\n";
#endif
#ifdef SHOWCASE_HAS_JSON
			Json::Writer w;
			w.beginObject().key("input").str(text).key("ok").boolean(true).endObject();
			ss << "JSON: " << w.text() << "\n";
#endif
			out->SetValue(wxString::FromUTF8(ss.str()));
		});
		p->SetSizer(s);
		book->AddPage(p, "Crypto / JSON");
	}
#endif

	// 8. Excel (.xlsx via OpenXLSX & .xls via libxls) tab
#if defined(APP_WITH_OPENXLSX) || defined(APP_WITH_LIBXLS)
	{
#ifdef SHOWCASE_HAS_EXCEL_PANEL
		auto* p = new ModuleShowcase::ExcelUI::ExcelShowcasePanel(book, accentOrDefault());
		book->AddPage(p, "Excel");
#else
		auto* p = new wxPanel(book);
		auto* s = new wxBoxSizer(wxVERTICAL);
		s->Add(new wxStaticText(p, wxID_ANY, "Excel module enabled (ExcelShowcasePanel.h not found)."), 0, wxALL, 8);
		p->SetSizer(s);
		book->AddPage(p, "Excel");
#endif
	}
#endif

	// 9. Advanced Math, Physics & 3D Surface/Vector Laboratory tab
#if defined(APP_WITH_MUPARSER) || defined(APP_WITH_EXPRTK) || defined(APP_WITH_EIGEN) || defined(APP_WITH_POCKETFFT) || defined(APP_WITH_KISSFFT) || defined(APP_WITH_SPECTRA) || defined(APP_WITH_GLM)
	{
#ifdef SHOWCASE_HAS_MATH_PANEL
		book->AddPage(new ModuleShowcase::MathUI::MathShowcasePanel(book, accentOrDefault()), "Math & 3D");
#else
		auto* p = new wxPanel(book);
		auto* s = new wxBoxSizer(wxVERTICAL);
		s->Add(new wxStaticText(p, wxID_ANY, "Math module enabled (MathShowcasePanel.h not found)."), 0, wxALL, 8);
		p->SetSizer(s);
		book->AddPage(p, "Math & 3D");
#endif
	}
#endif

	// 10. Compression, Archives, JSON/XML, fmt & spdlog tab
#if defined(APP_WITH_ZLIB) || defined(APP_WITH_ZSTD) || defined(APP_WITH_MINIZIP) || defined(APP_WITH_BIT7Z) || defined(APP_WITH_NLOHMANN_JSON) || defined(APP_WITH_YYJSON) || defined(APP_WITH_PUGIXML) || defined(APP_WITH_FMT) || defined(APP_WITH_SPDLOG)
	{
#ifdef SHOWCASE_HAS_ARCHIVES_PANEL
		book->AddPage(new ModuleShowcase::FormatsUI::ArchivesFormatsShowcasePanel(book, accentOrDefault(), mono), "Archives / Formats");
#else
		auto* p = new wxPanel(book);
		auto* s = new wxBoxSizer(wxVERTICAL);
		s->Add(new wxStaticText(p, wxID_ANY, "Archives / Formats modules enabled (ArchivesFormatsShowcasePanel.h not found)."), 0, wxALL, 8);
		p->SetSizer(s);
		book->AddPage(p, "Archives / Formats");
#endif
	}
#endif

	// 11. Raster Codecs & Typography (libpng, libjpeg-turbo, stb, FreeType) tab
#if defined(APP_WITH_LIBPNG) || defined(APP_WITH_LIBJPEG) || defined(APP_WITH_STB) || defined(APP_WITH_FREETYPE)
	{
#ifdef SHOWCASE_HAS_IMAGING_PANEL
		book->AddPage(new ModuleShowcase::ImagingUI::ImagingShowcasePanel(book, accentOrDefault(), mono), "Imaging / Fonts");
#else
		auto* p = new wxPanel(book);
		auto* s = new wxBoxSizer(wxVERTICAL);
		s->Add(new wxStaticText(p, wxID_ANY, "Imaging / Fonts modules enabled (ImagingShowcasePanel.h not found)."), 0, wxALL, 8);
		p->SetSizer(s);
		book->AddPage(p, "Imaging / Fonts");
#endif
	}
#endif

	// 12. Disassembler, Modbus & Network (Capstone, nanoMODBUS, libcurl) tab
#if defined(APP_WITH_CAPSTONE) || defined(APP_WITH_NANOMODBUS) || defined(APP_WITH_CURL)
	{
#ifdef SHOWCASE_HAS_DISASM_PANEL
		book->AddPage(new ModuleShowcase::ToolsProtoUI::DisasmProtocolsShowcasePanel(book, accentOrDefault(), mono), "Disasm / Protocols");
#else
		auto* p = new wxPanel(book);
		auto* s = new wxBoxSizer(wxVERTICAL);
		s->Add(new wxStaticText(p, wxID_ANY, "Disasm / Protocols modules enabled (DisasmProtocolsShowcasePanel.h not found)."), 0, wxALL, 8);
		p->SetSizer(s);
		book->AddPage(p, "Disasm / Protocols");
#endif
	}
#endif

	// 13. AI, LLM, Speech, Vision & Vector Search tab
#if defined(APP_WITH_LLAMA_CPP) || defined(APP_WITH_WHISPER_CPP) || defined(APP_WITH_ONNXRUNTIME) || defined(APP_WITH_OPENCV) || defined(APP_WITH_HNSWLIB) || defined(APP_WITH_USEARCH) || defined(APP_WITH_MLPACK)
	{
#ifdef SHOWCASE_HAS_AIML_PANEL
		book->AddPage(new ModuleShowcase::AiMlUI::AiMlShowcasePanel(book, accentOrDefault(), mono), "AI / ML / Vision");
#else
		auto* p = new wxPanel(book);
		auto* s = new wxBoxSizer(wxVERTICAL);
		s->Add(new wxStaticText(p, wxID_ANY, "AI / ML modules enabled (AiMlShowcasePanel.h not found)."), 0, wxALL, 8);
		p->SetSizer(s);
		book->AddPage(p, "AI / ML / Vision");
#endif
	}
#endif

	// 13b. Dedicated OpenCV 2D Primitives, 3D Geometry, Math Graphics & Tesseract OCR tab
#if defined(APP_WITH_OPENCV) || defined(APP_WITH_TESSERACT)
	{
#ifdef SHOWCASE_HAS_OPENCV_PANEL
#if defined(APP_WITH_OPENCV) && defined(APP_WITH_TESSERACT)
		const char* cvTabTitle = "OpenCV / OCR";
#elif defined(APP_WITH_TESSERACT)
		const char* cvTabTitle = "OCR (Tesseract)";
#else
		const char* cvTabTitle = "OpenCV";
#endif
		book->AddPage(new ModuleShowcase::OpenCvUI::OpenCvShowcasePanel(book, accentOrDefault(), mono), cvTabTitle);
#else
		auto* p = new wxPanel(book);
		auto* s = new wxBoxSizer(wxVERTICAL);
		s->Add(new wxStaticText(p, wxID_ANY, "OpenCV module enabled (OpenCvShowcasePanel.h not found)."), 0, wxALL, 8);
		p->SetSizer(s);
		book->AddPage(p, "OpenCV");
#endif
	}
#endif

	// 14. Analytics Databases, KV Stores & Config/Binary Serialization tab
#if defined(APP_WITH_DUCKDB) || defined(APP_WITH_LMDB) || defined(APP_WITH_ROCKSDB) || defined(APP_WITH_PROTOBUF) || defined(APP_WITH_FLATBUFFERS) || defined(APP_WITH_TOMLPLUSPLUS) || defined(APP_WITH_YAML_CPP)
	{
#ifdef SHOWCASE_HAS_DATADB_PANEL
		book->AddPage(new ModuleShowcase::DataDbUI::DataDbShowcasePanel(book, accentOrDefault(), mono), "Analytics / DB / Config");
#else
		auto* p = new wxPanel(book);
		auto* s = new wxBoxSizer(wxVERTICAL);
		s->Add(new wxStaticText(p, wxID_ANY, "Analytics / DB modules enabled (DataDbShowcasePanel.h not found)."), 0, wxALL, 8);
		p->SetSizer(s);
		book->AddPage(p, "Analytics / DB / Config");
#endif
	}
#endif

	// 15. HTTP, RPC, WebSocket, MQTT & IPC Messaging tab
#if defined(APP_WITH_CPP_HTTPLIB) || defined(APP_WITH_NNG) || defined(APP_WITH_ZEROMQ) || defined(APP_WITH_IXWEBSOCKET) || defined(APP_WITH_PAHO_MQTT) || defined(APP_WITH_GRPC)
	{
#ifdef SHOWCASE_HAS_NETIPC_PANEL
		book->AddPage(new ModuleShowcase::NetIpcUI::NetIpcShowcasePanel(book, accentOrDefault(), mono), "Net / IPC / RPC");
#else
		auto* p = new wxPanel(book);
		auto* s = new wxBoxSizer(wxVERTICAL);
		s->Add(new wxStaticText(p, wxID_ANY, "Net / IPC modules enabled (NetIpcShowcasePanel.h not found)."), 0, wxALL, 8);
		p->SetSizer(s);
		book->AddPage(p, "Net / IPC / RPC");
#endif
	}
#endif

	// 16. Systems, Parallelism, Wasm, JIT, AST & Security tab
#if defined(APP_WITH_TASKFLOW) || defined(APP_WITH_ONETBB) || defined(APP_WITH_ABSEIL) || defined(APP_WITH_MIMALLOC) || defined(APP_WITH_CLI11) || defined(APP_WITH_DOCTEST) || defined(APP_WITH_NANOBENCH) || defined(APP_WITH_WASMTIME) || defined(APP_WITH_TREESITTER) || defined(APP_WITH_ASMJIT) || defined(APP_WITH_YARA) || defined(APP_WITH_LLVM)
	{
#ifdef SHOWCASE_HAS_SYSPERF_PANEL
		book->AddPage(new ModuleShowcase::SystemsPerfUI::SystemsPerfShowcasePanel(book, accentOrDefault(), mono), "Systems / JIT / Wasm");
#else
		auto* p = new wxPanel(book);
		auto* s = new wxBoxSizer(wxVERTICAL);
		s->Add(new wxStaticText(p, wxID_ANY, "Systems / Compiler modules enabled (SystemsPerfShowcasePanel.h not found)."), 0, wxALL, 8);
		p->SetSizer(s);
		book->AddPage(p, "Systems / JIT / Wasm");
#endif
	}
#endif

	// 17. Graphics, CAD, Physics, Optimization, HDF5 & Multimedia tab
#if defined(APP_WITH_SDL3) || defined(APP_WITH_IMGUI) || defined(APP_WITH_BLEND2D) || defined(APP_WITH_SKIA) || defined(APP_WITH_ASSIMP) || defined(APP_WITH_JOLT) || defined(APP_WITH_CERES) || defined(APP_WITH_NLOPT) || defined(APP_WITH_OPENCASCADE) || defined(APP_WITH_CGAL) || defined(APP_WITH_HDF5) || defined(APP_WITH_FFMPEG) || defined(APP_WITH_MINIAUDIO)
	{
#ifdef SHOWCASE_HAS_CADMEDIA_PANEL
		book->AddPage(new ModuleShowcase::CadPhysicsMediaUI::CadPhysicsMediaShowcasePanel(book, accentOrDefault(), mono), "CAD / Physics / Media");
#else
		auto* p = new wxPanel(book);
		auto* s = new wxBoxSizer(wxVERTICAL);
		s->Add(new wxStaticText(p, wxID_ANY, "CAD / Physics / Media modules enabled (CadPhysicsMediaShowcasePanel.h not found)."), 0, wxALL, 8);
		p->SetSizer(s);
		book->AddPage(p, "CAD / Physics / Media");
#endif
	}
#endif
}

} // namespace ModuleShowcase
)CPP";
		}

		std::string buildDirectoryBuildProps(const Catalog& catalog, const Resolution& res, const ProjectConfig& cfg,
			const std::string& depsRelPrefix) {
			std::ostringstream ss;
			ss << "<Project>\n  <PropertyGroup>\n"
			   << "    <!-- Real application defaults to StrictDependencies=true (fail-fast before compiling).\n"
			   << "         The companion libsDemo project sets StrictDependencies=false. -->\n"
			   << "    <StrictDependencies Condition=\"'$(StrictDependencies)' == ''\">true</StrictDependencies>\n"
			   << "    <LinkKind Condition=\"'$(LinkKind)' == '' And $(Configuration.EndsWith('_DLL'))\">dll</LinkKind>\n"
			   << "    <LinkKind Condition=\"'$(LinkKind)' == ''\">lib</LinkKind>\n"
			   << "    <DepConfig Condition=\"'$(DepConfig)' == '' And $(Configuration.StartsWith('Debug'))\">Debug</DepConfig>\n"
			   << "    <DepConfig Condition=\"'$(DepConfig)' == ''\">Release</DepConfig>\n"
			   << "    <ArchShort Condition=\"'$(Platform)'=='x64'\">x64</ArchShort>\n"
			   << "    <ArchShort Condition=\"'$(Platform)'!='x64'\">x86</ArchShort>\n"
			   << "    <LibusbArch Condition=\"'$(Platform)'=='x64'\">MS64</LibusbArch>\n"
			   << "    <LibusbArch Condition=\"'$(Platform)'!='x64'\">MS32</LibusbArch>\n";
			for (const auto& libId : res.libraries) {
				const Library* lib = catalog.library(libId);
				if (!lib) continue;
				DepSetting ds;
				if (auto it = cfg.deps.find(libId); it != cfg.deps.end()) ds = it->second;
				const std::string envVar = ds.envVar.empty() ? lib->envVar : ds.envVar;
				const std::string folder = ds.folder.empty() ? lib->folder : ds.folder;
				const std::string fallback = ds.sharedRoot.empty()
					? ("$(SolutionDir)" + depsRelPrefix + "dependencies\\" + folder)
					: (ds.sharedRoot + "\\" + folder);
				const std::string prop = "DepRoot_" + libId;
				if (!envVar.empty()) {
					ss << "    <" << prop << " Condition=\"'$(" << envVar << ")' != '' And Exists('$(" << envVar << ")')\">$(" << envVar << ")</" << prop << ">\n";
					ss << "    <" << prop << " Condition=\"'$(" << prop << ")' == '' And Exists('" << fallback << "')\">" << fallback << "</" << prop << ">\n";
					ss << "    <" << prop << " Condition=\"'$(" << prop << ")' == '' And '$(" << envVar << ")' != ''\">$(" << envVar << ")</" << prop << ">\n";
					ss << "    <" << prop << " Condition=\"'$(" << prop << ")' == ''\">" << fallback << "</" << prop << ">\n";
					ss << "    <" << envVar << " Condition=\"'$(" << envVar << ")' == ''\">$(" << prop << ")</" << envVar << ">\n";
				}
				else {
					ss << "    <" << prop << ">" << fallback << "</" << prop << ">\n";
				}
			}
			// PoDoFo supports VC_PODOFO\<static|shared>\<x64|x86>\<Debug|Release>, VC_PODOFO\<x64|x86>\<Debug|Release>, and flat VC_PODOFO\include + lib.
			if (std::find(res.libraries.begin(), res.libraries.end(), "podofo") != res.libraries.end()) {
				const Library* plib = catalog.library("podofo");
				std::string lm = plib ? plib->defaultLink : "dynamic";
				if (auto dit = cfg.deps.find("podofo"); dit != cfg.deps.end() && !dit->second.linkMode.empty() && dit->second.linkMode != "default")
					lm = dit->second.linkMode;
				const std::string kind = (lm == "static") ? "static" : "shared";
				ss << "    <PodofoKind>" << kind << "</PodofoKind>\n"
				   << "    <PodofoDir>$(DepRoot_podofo)\\$(PodofoKind)\\$(ArchShort)\\$(DepConfig)</PodofoDir>\n";
			}
			if (std::find(res.libraries.begin(), res.libraries.end(), "libusb") != res.libraries.end()) {
				const Library* ulib = catalog.library("libusb");
				std::string lm = ulib ? ulib->defaultLink : "dynamic";
				if (auto dit = cfg.deps.find("libusb"); dit != cfg.deps.end() && !dit->second.linkMode.empty() && dit->second.linkMode != "default")
					lm = dit->second.linkMode;
				const std::string kind = (lm == "static") ? "static" : "dll";
				ss << "    <LibusbKind>" << kind << "</LibusbKind>\n";
			}
			if (std::find(res.libraries.begin(), res.libraries.end(), "wxgraph") != res.libraries.end()) {
				ss << "    <WxGraphKind Condition=\"'$(LinkKind)'=='dll'\">shared</WxGraphKind>\n"
				   << "    <WxGraphKind Condition=\"'$(LinkKind)'!='dll'\">static</WxGraphKind>\n";
			}
			ss << "  </PropertyGroup>\n"
			   << "</Project>\n";
			return ss.str();
		}

		std::string buildDirectoryBuildTargets(const Catalog& catalog, const Resolution& res, const ProjectConfig& cfg) {
			const bool isolateGrpc = needsGrpcIsolation(res);
			const auto isX64OnlyLib = [&](const std::string& libId) {
				const Library* lib = catalog.library(libId);
				return lib && lib->x64Only;
			};
			std::set<std::string> x64OnlyDefines;
			for (const auto& modId : res.modules) {
				const Module* mod = catalog.module(modId);
				if (!mod) continue;
				bool usesX64Only = false;
				for (const auto& lid : mod->libraries) {
					if (isX64OnlyLib(lid)) {
						usesX64Only = true;
						break;
					}
				}
				if (usesX64Only) {
					for (const auto& def : mod->defines) x64OnlyDefines.insert(def);
				}
			}
			std::ostringstream ss;
			ss << "<Project>\n"
			   << "  <PropertyGroup>\n"
			   << "    <ImportThirdPartyDeps Condition=\"'$(ImportThirdPartyDeps)' == ''\">true</ImportThirdPartyDeps>\n"
			   << "  </PropertyGroup>\n";
			if (!res.defines.empty() || !res.systemLibs.empty() || !res.libraries.empty()) {
				ss << "  <ItemDefinitionGroup Condition=\"'$(ImportThirdPartyDeps)' != 'false'\">\n    <ClCompile>\n"
				   << "      <AdditionalOptions>/bigobj %(AdditionalOptions)</AdditionalOptions>\n"
				   << "      <DisableSpecificWarnings>4251;%(DisableSpecificWarnings)</DisableSpecificWarnings>\n";
				if (!res.libraries.empty()) {
					auto appendIncDirs = [&](std::ostream& out, bool wantX64Only) {
						for (const auto& libId : res.libraries) {
							if (isolateGrpc && libId == "grpc") continue;
							const Library* lib = catalog.library(libId);
							if (!lib || lib->x64Only != wantX64Only) continue;
							if (!lib->includeDir.empty()) {
								out << "$(DepRoot_" << libId << ")\\" << lib->includeDir << ";";
							}
							out << "$(DepRoot_" << libId << ");";
							if (libId == "lua") {
								out << "$(DepRoot_lua)\\Builds\\include;";
							}
							if (libId == "wxgraph") {
								out << "$(DepRoot_wxgraph)\\build\\include;";
							}
							if (libId == "openxlsx") {
								out << "$(DepRoot_openxlsx)\\include\\OpenXLSX;";
							}
							if (libId == "freetype") {
								out << "$(DepRoot_freetype)\\include\\freetype2;";
							}
							if (libId == "libpng") {
								out << "$(DepRoot_libpng)\\include\\libpng16;$(DepRoot_libpng)\\include\\libpng18;";
							}
							if (libId == "minizip") {
								out << "$(DepRoot_minizip)\\include\\minizip-ng;$(DepRoot_minizip)\\include\\minizip;";
							}
							if (libId == "openssl") {
								out << "$(DepRoot_openssl)\\$(ArchShort)\\include;";
							}
							if (libId == "podofo") {
								out << "$(PodofoDir)\\include;"
								    << "$(DepRoot_podofo)\\shared\\$(ArchShort)\\$(DepConfig)\\include;"
								    << "$(DepRoot_podofo)\\static\\$(ArchShort)\\$(DepConfig)\\include;"
								    << "$(DepRoot_podofo)\\$(ArchShort)\\$(DepConfig)\\include;"
								    << "$(DepRoot_podofo)\\src;";
							}
						}
					};
					std::ostringstream commonInc, x64Inc;
					appendIncDirs(commonInc, false);
					appendIncDirs(x64Inc, true);
					if (!commonInc.str().empty()) {
						ss << "      <AdditionalIncludeDirectories>" << commonInc.str() << "%(AdditionalIncludeDirectories)</AdditionalIncludeDirectories>\n";
					}
					if (!x64Inc.str().empty()) {
						ss << "      <AdditionalIncludeDirectories Condition=\"'$(Platform)'=='x64'\">" << x64Inc.str() << "%(AdditionalIncludeDirectories)</AdditionalIncludeDirectories>\n";
					}
				}
				const bool hasPodofo = std::find(res.libraries.begin(), res.libraries.end(), "podofo") != res.libraries.end();
				const bool hasOpenXlsx = std::find(res.libraries.begin(), res.libraries.end(), "openxlsx") != res.libraries.end();
				ss << "      <PreprocessorDefinitions>WIN32_LEAN_AND_MEAN;";
				std::vector<std::string> deferredX64Defines;
				for (const auto& d : res.defines) {
					if (x64OnlyDefines.count(d)) deferredX64Defines.push_back(d);
					else ss << d << ";";
				}
				if (std::find(res.libraries.begin(), res.libraries.end(), "podofo") != res.libraries.end()) {
					const Library* plib = catalog.library("podofo");
					std::string lm = plib ? plib->defaultLink : "dynamic";
					if (auto dit = cfg.deps.find("podofo"); dit != cfg.deps.end() && !dit->second.linkMode.empty() && dit->second.linkMode != "default")
						lm = dit->second.linkMode;
					ss << (lm == "static" ? "PODOFO_STATIC;" : "PODOFO_SHARED;");
				}
				if (std::find(res.libraries.begin(), res.libraries.end(), "libsodium") != res.libraries.end()) {
					std::string lm = "default";
					if (auto dit = cfg.deps.find("libsodium"); dit != cfg.deps.end() && !dit->second.linkMode.empty())
						lm = dit->second.linkMode;
					if (lm != "dynamic") ss << "SODIUM_STATIC;";
				}
				const bool hasFmt = std::find(res.libraries.begin(), res.libraries.end(), "fmt") != res.libraries.end();
				const bool hasSpdlog = std::find(res.libraries.begin(), res.libraries.end(), "spdlog") != res.libraries.end();
				const bool spdlogHeaderOnly = hasSpdlog && (hasOpenXlsx || hasFmt);
				if (spdlogHeaderOnly) {
					if (hasFmt) ss << "SPDLOG_FMT_EXTERNAL;";
				} else if (hasSpdlog) {
					ss << "SPDLOG_COMPILED_LIB;";
				}
				ss << "%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				if (!deferredX64Defines.empty() || isolateGrpc) {
					ss << "      <PreprocessorDefinitions Condition=\"'$(Platform)'=='x64'\">";
					for (const auto& d : deferredX64Defines) ss << d << ";";
					if (isolateGrpc) ss << "APP_USE_GRPC_BRIDGE=1;";
					ss << "%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				}
				if (std::find(res.libraries.begin(), res.libraries.end(), "lua") != res.libraries.end()) {
					ss << "      <PreprocessorDefinitions Condition=\"'$(LinkKind)'=='dll'\">LUA_BUILD_AS_DLL;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				}
				if (std::find(res.libraries.begin(), res.libraries.end(), "serial") != res.libraries.end()) {
					ss << "      <PreprocessorDefinitions Condition=\"'$(LinkKind)'=='dll'\">SERIAL_USE_DLL;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				}
				if (std::find(res.libraries.begin(), res.libraries.end(), "wxgraph") != res.libraries.end()) {
					ss << "      <PreprocessorDefinitions Condition=\"'$(LinkKind)'=='dll'\">WXGRAPH_USE_DLL;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				}
				if (hasOpenXlsx) {
					ss << "      <PreprocessorDefinitions>FMT_HEADER_ONLY;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n"
					   << "      <PreprocessorDefinitions Condition=\"'$(LinkKind)'=='lib'\">OPENXLSX_STATIC_DEFINE;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				} else if (hasFmt && hasSpdlog) {
					ss << "      <PreprocessorDefinitions>FMT_HEADER_ONLY;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				}
				if (std::find(res.libraries.begin(), res.libraries.end(), "muparser") != res.libraries.end()) {
					ss << "      <PreprocessorDefinitions Condition=\"'$(LinkKind)'=='lib'\">MUPARSER_STATIC;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				}
				if (std::find(res.libraries.begin(), res.libraries.end(), "zlib") != res.libraries.end()) {
					ss << "      <PreprocessorDefinitions Condition=\"'$(LinkKind)'=='dll'\">ZLIB_DLL;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				}
				if (std::find(res.libraries.begin(), res.libraries.end(), "libcurl") != res.libraries.end()) {
					ss << "      <PreprocessorDefinitions Condition=\"'$(LinkKind)'=='lib'\">CURL_STATICLIB;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				}
				if (std::find(res.libraries.begin(), res.libraries.end(), "capstone") != res.libraries.end()) {
					ss << "      <PreprocessorDefinitions Condition=\"'$(LinkKind)'=='dll'\">CAPSTONE_SHARED;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				}
				if (std::find(res.libraries.begin(), res.libraries.end(), "blend2d") != res.libraries.end()) {
					ss << "      <PreprocessorDefinitions Condition=\"'$(LinkKind)'=='lib'\">BL_STATIC;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				}
				if (std::find(res.libraries.begin(), res.libraries.end(), "asmjit") != res.libraries.end()) {
					ss << "      <PreprocessorDefinitions Condition=\"'$(LinkKind)'=='lib'\">ASMJIT_STATIC;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				}
				if (std::find(res.libraries.begin(), res.libraries.end(), "zeromq") != res.libraries.end()) {
					ss << "      <PreprocessorDefinitions Condition=\"'$(LinkKind)'=='lib'\">ZMQ_STATIC;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				}
				if (std::find(res.libraries.begin(), res.libraries.end(), "glew") != res.libraries.end()) {
					ss << "      <PreprocessorDefinitions Condition=\"'$(LinkKind)'=='lib'\">GLEW_STATIC;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				}
				if (std::find(res.libraries.begin(), res.libraries.end(), "freeglut") != res.libraries.end()) {
					ss << "      <PreprocessorDefinitions Condition=\"'$(LinkKind)'=='lib'\">FREEGLUT_STATIC;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				}
				if (std::find(res.libraries.begin(), res.libraries.end(), "cgal") != res.libraries.end()) {
					ss << "      <PreprocessorDefinitions>CGAL_HEADER_ONLY;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				}
				if (std::find(res.libraries.begin(), res.libraries.end(), "onetbb") != res.libraries.end()) {
					ss << "      <PreprocessorDefinitions>__TBB_NO_IMPLICIT_LINKAGE=1;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				}
				if (std::find(res.libraries.begin(), res.libraries.end(), "jolt") != res.libraries.end()) {
					const std::string joltPlatCond = isX64OnlyLib("jolt") ? "'$(Platform)'=='x64'" : "";
					if (joltPlatCond.empty()) {
						ss << "      <PreprocessorDefinitions>JPH_DEBUG_RENDERER;JPH_PROFILE_ENABLED;JPH_OBJECT_STREAM;JPH_FLOATING_POINT_EXCEPTIONS_ENABLED;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n"
						   << "      <PreprocessorDefinitions Condition=\"'$(DepConfig)'=='Debug'\">JPH_ENABLE_ASSERTS;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n"
						   << "      <PreprocessorDefinitions Condition=\"'$(LinkKind)'=='dll'\">JPH_SHARED_LIBRARY;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
					} else {
						ss << "      <PreprocessorDefinitions Condition=\"'$(Platform)'=='x64'\">JPH_DEBUG_RENDERER;JPH_PROFILE_ENABLED;JPH_OBJECT_STREAM;JPH_FLOATING_POINT_EXCEPTIONS_ENABLED;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n"
						   << "      <PreprocessorDefinitions Condition=\"'$(Platform)'=='x64' And '$(DepConfig)'=='Debug'\">JPH_ENABLE_ASSERTS;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n"
						   << "      <PreprocessorDefinitions Condition=\"'$(Platform)'=='x64' And '$(LinkKind)'=='dll'\">JPH_SHARED_LIBRARY;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
					}
				}
				if (std::find(res.libraries.begin(), res.libraries.end(), "abseil") != res.libraries.end()) {
					if (isX64OnlyLib("abseil")) {
						ss << "      <PreprocessorDefinitions Condition=\"'$(Platform)'=='x64' And '$(LinkKind)'=='dll'\">ABSL_CONSUME_DLL;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
					} else {
						ss << "      <PreprocessorDefinitions Condition=\"'$(LinkKind)'=='dll'\">ABSL_CONSUME_DLL;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
					}
				}
				if (std::find(res.libraries.begin(), res.libraries.end(), "protobuf") != res.libraries.end()) {
					ss << "      <PreprocessorDefinitions Condition=\"'$(LinkKind)'=='dll'\">PROTOBUF_USE_DLLS;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				}
				if (hasSpdlog && !spdlogHeaderOnly) {
					ss << "      <PreprocessorDefinitions Condition=\"'$(LinkKind)'=='dll'\">SPDLOG_SHARED_LIB;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				}
				if (!hasOpenXlsx && hasFmt && !hasSpdlog) {
					ss << "      <PreprocessorDefinitions Condition=\"'$(LinkKind)'=='dll'\">FMT_SHARED;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				}
				if (std::find(res.libraries.begin(), res.libraries.end(), "paho_mqtt") != res.libraries.end()) {
					ss << "      <PreprocessorDefinitions Condition=\"'$(LinkKind)'=='dll'\">PAHO_MQTTPP_IMPORTS;%(PreprocessorDefinitions)</PreprocessorDefinitions>\n";
				}
				ss << "      <DisableSpecificWarnings>4390;4804;%(DisableSpecificWarnings)</DisableSpecificWarnings>\n"
				   << "    </ClCompile>\n    <Link>\n"
				   << "      <AdditionalOptions>/ignore:4099 /ignore:4098 /ignore:4075 /ignore:4006 /ignore:4088 %(AdditionalOptions)</AdditionalOptions>\n";
				if (std::find(res.libraries.begin(), res.libraries.end(), "libjpeg") != res.libraries.end()) {
					ss << "      <IgnoreSpecificDefaultLibraries Condition=\"'$(LinkKind)'=='lib' And Exists('$(DepRoot_libjpeg)')\">wxjpeg.lib;wxjpegd.lib;%(IgnoreSpecificDefaultLibraries)</IgnoreSpecificDefaultLibraries>\n";
				}
				if (!res.libraries.empty()) {
					auto appendLibDirs = [&](std::ostream& out, bool wantX64Only) {
						for (const auto& libId : res.libraries) {
							if (isolateGrpc && libId == "grpc") continue;
							const Library* lib = catalog.library(libId);
							if (!lib || lib->x64Only != wantX64Only) continue;
							if (libId == "wxwidgets") {
								continue; // TemplateApp.vcxproj sets $(WxLibDir) per Platform and _DLL.
							}
							if (libId == "wxgraph") {
								out << "$(DepRoot_wxgraph)\\$(DepConfig)\\$(ArchShort)\\$(WxGraphKind);"
								    << "$(DepRoot_wxgraph)\\build\\$(DepConfig)\\$(ArchShort)\\$(WxGraphKind);";
								continue;
							}
							if (!lib->libDir.empty()) {
								out << "$(DepRoot_" << libId << ")\\" << lib->libDir << ";";
							}
							if (libId == "rocksdb") {
								out << "$(DepRoot_rocksdb)\\$(ArchShort)\\$(DepConfig)\\lib;"
								    << "$(DepRoot_rocksdb)\\$(ArchShort)\\$(DepConfig)\\$(LinkKind);";
							} else {
								out << "$(DepRoot_" << libId << ")\\$(ArchShort)\\$(DepConfig)\\$(LinkKind);"
								    << "$(DepRoot_" << libId << ")\\$(ArchShort)\\$(DepConfig)\\lib;";
							}
							out << "$(DepRoot_" << libId << ")\\$(ArchShort)\\$(DepConfig)\\dll;"
							    << "$(DepRoot_" << libId << ")\\$(ArchShort)\\$(DepConfig);"
							    << "$(DepRoot_" << libId << ")\\lib\\$(DepConfig);"
							    << "$(DepRoot_" << libId << ")\\lib\\$(ArchShort)\\$(DepConfig);"
							    << "$(DepRoot_" << libId << ")\\lib\\$(Platform)\\$(DepConfig);"
							    << "$(DepRoot_" << libId << ")\\lib\\$(Platform);"
							    << "$(DepRoot_" << libId << ")\\lib;"
							    << "$(DepRoot_" << libId << ")\\stage\\lib;";
							if (libId == "lua") {
								out << "$(DepRoot_lua)\\Builds\\$(ArchShort)\\$(DepConfig)\\$(LinkKind);"
								    << "$(DepRoot_lua)\\Builds\\$(ArchShort)\\$(DepConfig)\\lib;"
								    << "$(DepRoot_lua)\\Builds\\$(ArchShort)\\$(DepConfig)\\dll;";
							}
							if (libId == "openssl") {
								out << "$(DepRoot_openssl)\\$(ArchShort)\\lib;";
							}
							if (libId == "podofo") {
								out << "$(PodofoDir)\\lib;$(PodofoDir)\\lib\\deps;"
								    << "$(DepRoot_podofo)\\shared\\$(ArchShort)\\$(DepConfig)\\lib;"
								    << "$(DepRoot_podofo)\\static\\$(ArchShort)\\$(DepConfig)\\lib;"
								    << "$(DepRoot_podofo)\\static\\$(ArchShort)\\$(DepConfig)\\lib\\deps;";
							}
							if (libId == "libusb") {
								out << "$(DepRoot_libusb)\\VS2025\\$(LibusbArch)\\$(LibusbKind);"
								    << "$(DepRoot_libusb)\\VS2022\\$(LibusbArch)\\$(LibusbKind);"
								    << "$(DepRoot_libusb)\\VS2019\\$(LibusbArch)\\$(LibusbKind);"
								    << "$(DepRoot_libusb)\\VS2025\\$(LibusbArch)\\dll;"
								    << "$(DepRoot_libusb)\\VS2022\\$(LibusbArch)\\dll;";
							}
						}
					};
					std::ostringstream commonLibDirs, x64LibDirs;
					appendLibDirs(commonLibDirs, false);
					appendLibDirs(x64LibDirs, true);
					if (!commonLibDirs.str().empty()) {
						ss << "      <AdditionalLibraryDirectories>" << commonLibDirs.str() << "%(AdditionalLibraryDirectories)</AdditionalLibraryDirectories>\n";
					}
					if (!x64LibDirs.str().empty()) {
						ss << "      <AdditionalLibraryDirectories Condition=\"'$(Platform)'=='x64'\">" << x64LibDirs.str() << "%(AdditionalLibraryDirectories)</AdditionalLibraryDirectories>\n";
					}
				}
				ss << "      <AdditionalDependencies>";
				for (const auto& sl : res.systemLibs) ss << sl << ";";
				ss << "%(AdditionalDependencies)</AdditionalDependencies>\n";
				ss << "    </Link>\n  </ItemDefinitionGroup>\n";
				// Only link third-party .lib files in strict mode (the real app); libsDemo is header/sandbox-only so missing .libs don't break its link.
				// Because Directory.Build.targets is evaluated after libsDemo.vcxproj sets <StrictDependencies>false</StrictDependencies>, this condition works reliably.
				if (hasPodofo) {
					ss << "  <PropertyGroup Condition=\"'$(ImportThirdPartyDeps)' != 'false' And '$(PodofoKind)'=='static' And Exists('$(PodofoDir)\\lib\\deps')\">\n"
					   << "    <_PodofoDepLibs>$([System.IO.Directory]::GetFiles('$(PodofoDir)\\lib\\deps', '*.lib'))</_PodofoDepLibs>\n"
					   << "  </PropertyGroup>\n";
				}
				if (hasOpenXlsx) {
					ss << "  <PropertyGroup Condition=\"'$(ImportThirdPartyDeps)' != 'false' And '$(LinkKind)'=='lib' And Exists('$(DepRoot_openxlsx)\\$(ArchShort)\\$(DepConfig)\\lib')\">\n"
					   << "    <_OpenXlsxDepLibs>$([System.IO.Directory]::GetFiles('$(DepRoot_openxlsx)\\$(ArchShort)\\$(DepConfig)\\lib', '*.lib'))</_OpenXlsxDepLibs>\n"
					   << "  </PropertyGroup>\n";
				}
				for (const auto& libId : res.libraries) {
					if (isolateGrpc && libId == "grpc") continue;
					const Library* lib = catalog.library(libId);
					if (!lib) continue;
					if (std::find(lib->libs.begin(), lib->libs.end(), "*.lib") != lib->libs.end()) {
						const std::string archCond = lib->x64Only ? " And '$(Platform)'=='x64'" : "";
						ss << "  <PropertyGroup Condition=\"'$(ImportThirdPartyDeps)' != 'false'" << archCond << " And Exists('$(DepRoot_" << libId << ")\\$(ArchShort)\\$(DepConfig)\\$(LinkKind)')\">\n"
						   << "    <_WildLibs_" << libId << ">$([System.IO.Directory]::GetFiles('$(DepRoot_" << libId << ")\\$(ArchShort)\\$(DepConfig)\\$(LinkKind)', '*.lib'))</_WildLibs_" << libId << ">\n"
						   << "  </PropertyGroup>\n"
						   << "  <PropertyGroup Condition=\"'$(ImportThirdPartyDeps)' != 'false'" << archCond << " And '$(_WildLibs_" << libId << ")'=='' And Exists('$(DepRoot_" << libId << ")\\lib')\">\n"
						   << "    <_WildLibs_" << libId << ">$([System.IO.Directory]::GetFiles('$(DepRoot_" << libId << ")\\lib', '*.lib'))</_WildLibs_" << libId << ">\n"
						   << "  </PropertyGroup>\n";
					}
				}
				std::ostringstream strictCommonLibs, strictX64Libs;
				for (const auto& libId : res.libraries) {
					if (isolateGrpc && libId == "grpc") continue;
					const Library* lib = catalog.library(libId);
					if (!lib) continue;
					std::ostream& dst = lib->x64Only ? strictX64Libs : strictCommonLibs;
					for (const auto& l : lib->libs) {
						if (l == "*.lib") dst << "$(_WildLibs_" << libId << ");";
						else dst << l << ";";
					}
				}
				if (hasPodofo) {
					strictCommonLibs << "$(_PodofoDepLibs);";
				}
				if (hasOpenXlsx) {
					strictCommonLibs << "$(_OpenXlsxDepLibs);";
				}
				if (!strictCommonLibs.str().empty()) {
					ss << "  <ItemDefinitionGroup Condition=\"'$(ImportThirdPartyDeps)' != 'false' And '$(StrictDependencies)' != 'false'\">\n    <Link>\n      <AdditionalDependencies>"
					   << strictCommonLibs.str()
					   << "%(AdditionalDependencies)</AdditionalDependencies>\n    </Link>\n  </ItemDefinitionGroup>\n";
				}
				if (!strictX64Libs.str().empty()) {
					ss << "  <ItemDefinitionGroup Condition=\"'$(ImportThirdPartyDeps)' != 'false' And '$(StrictDependencies)' != 'false' And '$(Platform)'=='x64'\">\n    <Link>\n      <AdditionalDependencies>"
					   << strictX64Libs.str()
					   << "%(AdditionalDependencies)</AdditionalDependencies>\n    </Link>\n  </ItemDefinitionGroup>\n";
				}
				if (hasPodofo) {
					ss << "  <ItemDefinitionGroup Condition=\"'$(ImportThirdPartyDeps)' != 'false' And '$(StrictDependencies)' != 'false' And '$(PodofoKind)'=='static'\">\n    <Link>\n      <AdditionalDependencies>podofo_private.lib;podofo_3rdparty.lib;%(AdditionalDependencies)</AdditionalDependencies>\n    </Link>\n  </ItemDefinitionGroup>\n";
				}
				// In non-strict libsDemo mode, link each library only if its DepRoot folder exists on disk so interactive tabs work for installed libs without breaking missing ones.
				for (const auto& libId : res.libraries) {
					if (isolateGrpc && libId == "grpc") continue;
					const Library* lib = catalog.library(libId);
					if (!lib) continue;
					if (lib->libs.empty()) continue;
					const std::string archCond = lib->x64Only ? " And '$(Platform)'=='x64'" : "";
					ss << "  <ItemDefinitionGroup Condition=\"'$(ImportThirdPartyDeps)' != 'false' And '$(StrictDependencies)' == 'false'" << archCond << " And Exists('$(DepRoot_" << libId << ")')\">\n"
					   << "    <Link>\n      <AdditionalDependencies>";
					for (const auto& l : lib->libs) {
						if (l == "*.lib") ss << "$(_WildLibs_" << libId << ");";
						else ss << l << ";";
					}
					if (libId == "podofo") ss << "$(_PodofoDepLibs);";
					if (libId == "openxlsx") ss << "$(_OpenXlsxDepLibs);";
					ss << "%(AdditionalDependencies)</AdditionalDependencies>\n    </Link>\n  </ItemDefinitionGroup>\n";
				}
				const bool hasSqlite3mc = std::find(res.libraries.begin(), res.libraries.end(), "sqlite3mc") != res.libraries.end();
				const bool hasSodium = std::find(res.libraries.begin(), res.libraries.end(), "libsodium") != res.libraries.end();
				const bool hasSkia = std::find(res.libraries.begin(), res.libraries.end(), "skia") != res.libraries.end();
				if (hasSqlite3mc && hasSodium) {
					ss << "  <ItemDefinitionGroup Condition=\"'$(ImportThirdPartyDeps)' != 'false' And '$(LinkKind)'=='lib'\">\n    <Link>\n      <AdditionalOptions>/FORCE:MULTIPLE %(AdditionalOptions)</AdditionalOptions>\n    </Link>\n  </ItemDefinitionGroup>\n";
				}
				if (hasSkia) {
					ss << "  <ItemDefinitionGroup Condition=\"'$(ImportThirdPartyDeps)' != 'false' And '$(LinkKind)'=='dll'\">\n    <Link>\n      <AdditionalOptions>/FORCE:MULTIPLE %(AdditionalOptions)</AdditionalOptions>\n    </Link>\n  </ItemDefinitionGroup>\n";
				}
				if (hasPodofo) {
					ss << "  <ItemDefinitionGroup Condition=\"'$(ImportThirdPartyDeps)' != 'false' And '$(StrictDependencies)' == 'false' And '$(PodofoKind)'=='static' And Exists('$(DepRoot_podofo)')\">\n"
					   << "    <Link>\n      <AdditionalDependencies>podofo_private.lib;podofo_3rdparty.lib;%(AdditionalDependencies)</AdditionalDependencies>\n    </Link>\n  </ItemDefinitionGroup>\n";
				}
			}
			ss << "  <Target Name=\"CopyResolvedDependencyDlls\" AfterTargets=\"Build\" Condition=\"'$(ImportThirdPartyDeps)' != 'false'\">\n"
			   << "    <Delete Condition=\"'$(LinkKind)'=='lib'\" Files=\"$(OutDir)sqlite3.dll;$(OutDir)sqlite3mc_x64.dll;$(OutDir)sqlite3mc_x86.dll;$(OutDir)serial.dll;$(OutDir)lua.dll;$(OutDir)libsodium.dll;$(OutDir)wxGraph.dll;$(OutDir)OpenXLSX.dll;$(OutDir)xlsreader.dll;$(OutDir)muparser.dll;$(OutDir)zlib.dll;$(OutDir)zlibd.dll;$(OutDir)zlib1.dll;$(OutDir)zlib1d.dll;$(OutDir)libz.dll;$(OutDir)libzd.dll;$(OutDir)freetype.dll;$(OutDir)freetyped.dll;$(OutDir)zstd.dll;$(OutDir)minizip.dll;$(OutDir)libpng16.dll;$(OutDir)libpng16d.dll;$(OutDir)libpng18.dll;$(OutDir)libpng18d.dll;$(OutDir)jpeg62.dll;$(OutDir)jpeg8.dll;$(OutDir)yyjson.dll;$(OutDir)pugixml.dll;$(OutDir)capstone.dll;$(OutDir)nanomodbus.dll;$(OutDir)libcurl.dll;$(OutDir)libcurl-d.dll;$(OutDir)fmt.dll;$(OutDir)fmtd.dll;$(OutDir)spdlog.dll;$(OutDir)spdlogd.dll\" ContinueOnError=\"true\" />\n";
			if (std::find(res.libraries.begin(), res.libraries.end(), "podofo") != res.libraries.end()) {
				ss << "    <Exec Condition=\"'$(PodofoKind)'=='shared'\" Command=\"if exist &quot;$(PodofoDir)\\bin\\*.dll&quot; xcopy /y /d &quot;$(PodofoDir)\\bin\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n"
				   << "    <Exec Condition=\"'$(PodofoKind)'=='shared'\" Command=\"if exist &quot;$(DepRoot_podofo)\\shared\\$(ArchShort)\\$(DepConfig)\\bin\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_podofo)\\shared\\$(ArchShort)\\$(DepConfig)\\bin\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n"
				   << "    <Exec Condition=\"'$(PodofoKind)'=='shared'\" Command=\"if exist &quot;$(DepRoot_podofo)\\bin\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_podofo)\\bin\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n";
			}
			if (std::find(res.libraries.begin(), res.libraries.end(), "sqlite3") != res.libraries.end()) {
				ss << "    <Exec Condition=\"'$(LinkKind)'=='dll'\" Command=\"if exist &quot;$(DepRoot_sqlite3)\\$(ArchShort)\\$(DepConfig)\\dll\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_sqlite3)\\$(ArchShort)\\$(DepConfig)\\dll\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n";
			}
			if (std::find(res.libraries.begin(), res.libraries.end(), "sqlite3mc") != res.libraries.end()) {
				ss << "    <Exec Condition=\"'$(LinkKind)'=='dll'\" Command=\"if exist &quot;$(DepRoot_sqlite3mc)\\$(ArchShort)\\$(DepConfig)\\dll\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_sqlite3mc)\\$(ArchShort)\\$(DepConfig)\\dll\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n";
			}
			if (std::find(res.libraries.begin(), res.libraries.end(), "serial") != res.libraries.end()) {
				ss << "    <Exec Condition=\"'$(LinkKind)'=='dll'\" Command=\"if exist &quot;$(DepRoot_serial)\\$(ArchShort)\\$(DepConfig)\\dll\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_serial)\\$(ArchShort)\\$(DepConfig)\\dll\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n";
			}
			if (std::find(res.libraries.begin(), res.libraries.end(), "lua") != res.libraries.end()) {
				ss << "    <Exec Condition=\"'$(LinkKind)'=='dll'\" Command=\"if exist &quot;$(DepRoot_lua)\\$(ArchShort)\\$(DepConfig)\\dll\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_lua)\\$(ArchShort)\\$(DepConfig)\\dll\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n"
				   << "    <Exec Condition=\"'$(LinkKind)'=='dll'\" Command=\"if exist &quot;$(DepRoot_lua)\\Builds\\$(ArchShort)\\$(DepConfig)\\dll\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_lua)\\Builds\\$(ArchShort)\\$(DepConfig)\\dll\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n";
			}
			if (std::find(res.libraries.begin(), res.libraries.end(), "libsodium") != res.libraries.end()) {
				ss << "    <Exec Condition=\"'$(LinkKind)'=='dll'\" Command=\"if exist &quot;$(DepRoot_libsodium)\\$(ArchShort)\\$(DepConfig)\\dll\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_libsodium)\\$(ArchShort)\\$(DepConfig)\\dll\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n";
			}
			if (std::find(res.libraries.begin(), res.libraries.end(), "openssl") != res.libraries.end()) {
				ss << "    <Exec Command=\"if exist &quot;$(DepRoot_openssl)\\$(ArchShort)\\$(DepConfig)\\dll\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_openssl)\\$(ArchShort)\\$(DepConfig)\\dll\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n"
				   << "    <Exec Command=\"if exist &quot;$(DepRoot_openssl)\\$(ArchShort)\\$(DepConfig)\\bin\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_openssl)\\$(ArchShort)\\$(DepConfig)\\bin\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n"
				   << "    <Exec Command=\"if exist &quot;$(DepRoot_openssl)\\$(ArchShort)\\bin\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_openssl)\\$(ArchShort)\\bin\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n"
				   << "    <Exec Command=\"if exist &quot;$(DepRoot_openssl)\\$(ArchShort)\\lib\\ossl-modules\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_openssl)\\$(ArchShort)\\lib\\ossl-modules\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n"
				   << "    <Exec Command=\"if exist &quot;$(DepRoot_openssl)\\lib\\$(Platform)\\$(DepConfig)\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_openssl)\\lib\\$(Platform)\\$(DepConfig)\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n"
				   << "    <Exec Command=\"if exist &quot;$(DepRoot_openssl)\\lib\\$(Platform)\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_openssl)\\lib\\$(Platform)\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n"
				   << "    <Exec Command=\"if exist &quot;$(DepRoot_openssl)\\bin\\$(Platform)\\$(DepConfig)\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_openssl)\\bin\\$(Platform)\\$(DepConfig)\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n"
				   << "    <Exec Command=\"if exist &quot;$(DepRoot_openssl)\\bin\\$(ArchShort)\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_openssl)\\bin\\$(ArchShort)\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n"
				   << "    <Exec Condition=\"'$(Platform)'=='x64'\" Command=\"if exist &quot;$(DepRoot_openssl)\\bin\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_openssl)\\bin\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n";
			}
			if (std::find(res.libraries.begin(), res.libraries.end(), "libusb") != res.libraries.end()) {
				ss << "    <Exec Condition=\"'$(LibusbKind)'=='dll'\" Command=\"if exist &quot;$(DepRoot_libusb)\\VS2025\\$(LibusbArch)\\dll\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_libusb)\\VS2025\\$(LibusbArch)\\dll\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n"
				   << "    <Exec Condition=\"'$(LibusbKind)'=='dll'\" Command=\"if exist &quot;$(DepRoot_libusb)\\VS2022\\$(LibusbArch)\\dll\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_libusb)\\VS2022\\$(LibusbArch)\\dll\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n"
				   << "    <Exec Condition=\"'$(LibusbKind)'=='dll'\" Command=\"if exist &quot;$(DepRoot_libusb)\\bin\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_libusb)\\bin\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n";
			}
			if (std::find(res.libraries.begin(), res.libraries.end(), "wxgraph") != res.libraries.end()) {
				ss << "    <Exec Condition=\"'$(WxGraphKind)'=='shared'\" Command=\"if exist &quot;$(DepRoot_wxgraph)\\$(DepConfig)\\$(ArchShort)\\shared\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_wxgraph)\\$(DepConfig)\\$(ArchShort)\\shared\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n"
				   << "    <Exec Condition=\"'$(WxGraphKind)'=='shared'\" Command=\"if exist &quot;$(DepRoot_wxgraph)\\build\\$(DepConfig)\\$(ArchShort)\\shared\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_wxgraph)\\build\\$(DepConfig)\\$(ArchShort)\\shared\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n";
			}
			if (std::find(res.libraries.begin(), res.libraries.end(), "bit7z") != res.libraries.end()) {
				ss << "    <Exec Command=\"if exist &quot;$(DepRoot_bit7z)\\$(ArchShort)\\$(DepConfig)\\bin\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_bit7z)\\$(ArchShort)\\$(DepConfig)\\bin\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n"
				   << "    <Exec Command=\"if exist &quot;$(DepRoot_bit7z)\\$(ArchShort)\\$(DepConfig)\\dll\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_bit7z)\\$(ArchShort)\\$(DepConfig)\\dll\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n"
				   << "    <Exec Command=\"if exist &quot;$(DepRoot_bit7z)\\bin\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_bit7z)\\bin\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n";
			}
			if (std::find(res.libraries.begin(), res.libraries.end(), "tesseract") != res.libraries.end()) {
				ss << "    <Exec Command=\"if exist &quot;$(DepRoot_tesseract)\\tessdata\\*.traineddata&quot; (if not exist &quot;$(OutDir)tessdata&quot; mkdir &quot;$(OutDir)tessdata&quot; &amp; xcopy /y /d &quot;$(DepRoot_tesseract)\\tessdata\\*.traineddata&quot; &quot;$(OutDir)tessdata\\&quot;)\" IgnoreExitCode=\"true\" />\n";
			}
			if (std::find(res.libraries.begin(), res.libraries.end(), "whisper_cpp") != res.libraries.end()) {
				ss << "    <Exec Command=\"if exist &quot;$(DepRoot_whisper_cpp)\\models\\*.bin&quot; (if not exist &quot;$(OutDir)models&quot; mkdir &quot;$(OutDir)models&quot; &amp; xcopy /y /d &quot;$(DepRoot_whisper_cpp)\\models\\*.bin&quot; &quot;$(OutDir)models\\&quot;)\" IgnoreExitCode=\"true\" />\n";
			}
			for (const auto& libId : res.libraries) {
				if (isolateGrpc && libId == "grpc") continue;
				if (libId == "wxwidgets" || libId == "podofo" || libId == "sqlite3" || libId == "sqlite3mc" ||
					libId == "serial" || libId == "lua" || libId == "libsodium" || libId == "openssl" ||
					libId == "libusb" || libId == "wxgraph" || libId == "bit7z") {
					continue;
				}
				const Library* lib = catalog.library(libId);
				if (!lib || (lib->libs.empty() && lib->dlls.empty())) continue;
				const std::string dllCond = lib->x64Only ? "'$(Platform)'=='x64' And '$(LinkKind)'=='dll'" : "'$(LinkKind)'=='dll'";
				const std::string binAttr = lib->x64Only ? " Condition=\"'$(Platform)'=='x64'\"" : "";
				ss << "    <Exec Condition=\"" << dllCond << "\" Command=\"if exist &quot;$(DepRoot_" << libId << ")\\$(ArchShort)\\$(DepConfig)\\dll\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_" << libId << ")\\$(ArchShort)\\$(DepConfig)\\dll\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n"
				   << "    <Exec" << binAttr << " Command=\"if exist &quot;$(DepRoot_" << libId << ")\\bin\\*.dll&quot; xcopy /y /d &quot;$(DepRoot_" << libId << ")\\bin\\*.dll&quot; &quot;$(OutDir)&quot;\" IgnoreExitCode=\"true\" />\n";
			}
			ss << "  </Target>\n";
			if (isolateGrpc) {
				const std::string grpcArchCond = isX64OnlyLib("grpc") ? " And '$(Platform)'=='x64'" : "";
				ss << "  <Target Name=\"BuildGrpcBridge\" BeforeTargets=\"PrepareForBuild\" DependsOnTargets=\"CheckResolvedDependencies\" Condition=\"'$(ImportThirdPartyDeps)' != 'false' And '$(StrictDependencies)' != 'false'" << grpcArchCond << " And Exists('$(DepRoot_grpc)') And Exists('$(MSBuildThisFileDirectory)GrpcBridge.vcxproj')\">\n"
				   << "    <MSBuild Projects=\"$(MSBuildThisFileDirectory)GrpcBridge.vcxproj\" Targets=\"Build\" Properties=\"Configuration=$(Configuration);Platform=$(Platform)\" />\n"
				   << "  </Target>\n";
			}
			ss << "  <Target Name=\"CheckResolvedDependencies\" BeforeTargets=\"PrepareForBuild\" Condition=\"'$(ImportThirdPartyDeps)' != 'false'\">\n";
			for (const auto& libId : res.libraries) {
				const Library* lib = catalog.library(libId);
				if (!lib) continue;
				const std::string archCond = lib->x64Only ? " And '$(Platform)'=='x64'" : "";
				ss << "    <Error Condition=\"'$(StrictDependencies)' != 'false'" << archCond << " And !Exists('$(DepRoot_" << libId << ")')\" "
				   << "Text=\"[wxAppCreator] FAIL-FAST: Library '" << lib->name << "' (" << libId << ") not found at '$(DepRoot_" << libId << ")' (env var: " << lib->envVar << "). Build 'libsDemo' instead to test without all libraries installed.\" />\n";
				if (libId == "grpc" && !isolateGrpc) {
					ss << "    <Error Condition=\"'$(StrictDependencies)' != 'false'" << archCond << " And Exists('$(DepRoot_grpc)') And '$(_WildLibs_grpc)'==''\" "
					   << "Text=\"[wxAppCreator] FAIL-FAST: No gRPC $(Platform) ($(ArchShort)/$(DepConfig)) .lib files found under '$(DepRoot_grpc)'. Remove $(Platform) from builds or install $(ArchShort) gRPC libraries.\" />\n";
				}
				ss << "    <Warning Condition=\"'$(StrictDependencies)' == 'false'" << archCond << " And !Exists('$(DepRoot_" << libId << ")')\" "
				   << "Text=\"[libsDemo] Library '" << lib->name << "' (" << libId << ") not found at '$(DepRoot_" << libId << ")' (env var: " << lib->envVar << ").\" />\n";
				if (lib->x64Only) {
					ss << "    <Message Importance=\"high\" Condition=\"'$(Platform)'!='x64'\" "
					   << "Text=\"[wxAppCreator] Note: skipping x64-only library '" << lib->name << "' (" << libId << ") on $(Platform) build.\" />\n";
				}
			}
			ss << "  </Target>\n";
			ss << "</Project>\n";
			return ss.str();
		}

		std::string buildNoticesMd(const Catalog& catalog, const Resolution& res) {
			std::ostringstream ss;
			ss << "# Third-Party Notices\n\n"
			   << "This project uses the following third-party libraries:\n\n"
			   << "| Library | Version | License | Source |\n|---|---|---|---|\n";
			for (const auto& libId : res.libraries) {
				const Library* lib = catalog.library(libId);
				if (!lib) continue;
				ss << "| " << lib->name << " | " << lib->version << " | " << lib->license << " | " << lib->url << " |\n";
			}
			return ss.str();
		}

		std::string buildLockJson(const Resolution& res, const ProjectConfig& cfg) {
			Json::Writer w;
			w.beginObject();
			w.key("creatorVersion").str(kCreatorVersion);
			w.key("appName").str(cfg.appName);
			w.key("identifier").str(cfg.identifier);
			w.key("license").str(cfg.licenseSpdx);
			w.key("theme").str(cfg.theme);
			w.key("accentHex").str(cfg.accentHex);
			w.key("modules").beginArray();
			for (const auto& m : res.modules) w.str(m);
			w.endArray();
			w.key("libraries").beginArray();
			for (const auto& l : res.libraries) w.str(l);
			w.endArray();
			w.key("languages").beginArray();
			for (const auto& lang : cfg.languages) w.str(lang);
			w.endArray();
			w.endObject();
			return w.text() + "\n";
		}

		std::string buildFetchDepsPs1(const Catalog& catalog, const Resolution& res, const ProjectConfig& cfg) {
			std::ostringstream ss;
			ss << "# Generated by wxAppCreator " << kCreatorVersion << "\n"
			   << "# Downloads/stages project-local dependencies under dependencies\\.\n"
			   << "$ErrorActionPreference = 'Stop'\n"
			   << "$depsRoot = Join-Path $PSScriptRoot '..\\dependencies'\n"
			   << "New-Item -ItemType Directory -Force -Path $depsRoot | Out-Null\n\n";
			for (const auto& libId : res.libraries) {
				const Library* lib = catalog.library(libId);
				if (!lib) continue;
				DepSetting ds;
				if (auto it = cfg.deps.find(libId); it != cfg.deps.end()) ds = it->second;
				const std::string folder = ds.folder.empty() ? lib->folder : ds.folder;
				ss << "# " << lib->name << " " << lib->version << " (" << ToString(ds.mode) << ")\n";
				ss << "Write-Host '[" << lib->id << "] target: " << folder << "  url: " << lib->url << "'\n";
			}
			return ss.str();
		}

		std::string adjustVcxprojForSubdir(std::string xml, const std::string& relUp) {
			if (relUp.empty()) return xml;
			for (const char* dir : { "include\\", "src\\", "art\\", "languages\\", "tests\\", "LICENSE.md", "README.md", "COPYING" }) {
				const std::string needle = std::string("Include=\"") + dir;
				xml = replaceAll(xml, needle, std::string("Include=\"") + relUp + dir);
			}
			xml = replaceAll(xml, "<ResourceCompile Include=\"", std::string("<ResourceCompile Include=\"") + relUp);
			xml = replaceAll(xml, "$(ProjectDir)include;", std::string("$(ProjectDir)") + relUp + "include;");
			xml = replaceAll(xml, "<AdditionalIncludeDirectories>include;", std::string("<AdditionalIncludeDirectories>") + relUp + "include;");
			xml = replaceAll(xml, "$(ProjectDir)languages\\", std::string("$(ProjectDir)") + relUp + "languages\\");
			xml = replaceAll(xml, "$(MSBuildProjectDirectory)\\include\\", std::string("$(MSBuildProjectDirectory)\\") + relUp + "include\\");
			xml = replaceAll(xml, "$(MSBuildProjectDirectory)\\languages", std::string("$(MSBuildProjectDirectory)\\") + relUp + "languages");
			xml = replaceAll(xml, "<OutDir>Builds\\", std::string("<OutDir>") + relUp + "Builds\\");
			xml = replaceAll(xml, "<IntDir>obj\\", std::string("<IntDir>") + relUp + "obj\\");
			xml = replaceAll(xml, "<OutDir>$(SolutionDir)Builds\\", std::string("<OutDir>$(SolutionDir)") + relUp + "Builds\\");
			xml = replaceAll(xml, "<IntDir>$(SolutionDir)obj\\", std::string("<IntDir>$(SolutionDir)") + relUp + "obj\\");
			return xml;
		}

		std::string buildCMakeLists(const ProjectConfig& cfg, const Resolution& res, const Catalog& catalog,
			const std::vector<std::string>& sources, const std::string& relUpPosix) {
			std::ostringstream ss;
			ss << "cmake_minimum_required(VERSION 3.20)\n"
			   << "project(" << cfg.identifier << " LANGUAGES CXX)\n\n"
			   << "set(CMAKE_CXX_STANDARD 20)\n"
			   << "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n"
			   << "set(CMAKE_CXX_EXTENSIONS OFF)\n\n"
			   << "if(NOT WIN32 AND EXISTS \"$ENV{HOME}/.config/wxAppCreator/env.sh\")\n"
			   << "  file(STRINGS \"$ENV{HOME}/.config/wxAppCreator/env.sh\" _wxac_env_lines)\n"
			   << "  foreach(_line IN LISTS _wxac_env_lines)\n"
			   << "    if(_line MATCHES \"^export ([A-Za-z0-9_]+)=\\\"?([^\\\"]*)\\\"?$\")\n"
			   << "      if(NOT DEFINED ENV{${CMAKE_MATCH_1}})\n"
			   << "        set(ENV{${CMAKE_MATCH_1}} \"${CMAKE_MATCH_2}\")\n"
			   << "      endif()\n"
			   << "    endif()\n"
			   << "  endforeach()\n"
			   << "endif()\n\n"
			   << "find_package(wxWidgets REQUIRED COMPONENTS core base adv)\n"
			   << "include(${wxWidgets_USE_FILE})\n"
			   << "find_package(Threads REQUIRED)\n\n"
			   << "set(APP_EXTRA_INCLUDES)\n"
			   << "set(APP_EXTRA_LIBS)\n"
			   << "function(wxac_add_env_lib env_name)\n"
			   << "  if(DEFINED ENV{${env_name}} AND EXISTS \"$ENV{${env_name}}\")\n"
			   << "    set(_root \"$ENV{${env_name}}\")\n"
			   << "    if(EXISTS \"${_root}/include\")\n"
			   << "      list(APPEND APP_EXTRA_INCLUDES \"${_root}/include\")\n"
			   << "    else()\n"
			   << "      list(APPEND APP_EXTRA_INCLUDES \"${_root}\")\n"
			   << "    endif()\n"
			   << "    if(WIN32)\n"
			   << "      file(GLOB _libs \"${_root}/lib/x64/Release/*.lib\" \"${_root}/lib/*.lib\")\n"
			   << "    else()\n"
			   << "      file(GLOB _libs \"${_root}/lib/*.a\" \"${_root}/lib/*.so\" \"${_root}/lib64/*.a\" \"${_root}/lib64/*.so\")\n"
			   << "    endif()\n"
			   << "    list(APPEND APP_EXTRA_LIBS ${_libs})\n"
			   << "    set(APP_EXTRA_INCLUDES \"${APP_EXTRA_INCLUDES}\" PARENT_SCOPE)\n"
			   << "    set(APP_EXTRA_LIBS \"${APP_EXTRA_LIBS}\" PARENT_SCOPE)\n"
			   << "  endif()\n"
			   << "endfunction()\n\n";
			for (const auto& libId : res.libraries) {
				const Library* lib = catalog.library(libId);
				if (lib && !lib->envVar.empty()) {
					ss << "wxac_add_env_lib(" << lib->envVar << ")\n";
				}
			}
			ss << "\nset(APP_SOURCES\n";
			for (const auto& s : sources) ss << "  " << relUpPosix << s << "\n";
			ss << ")\n\n"
			   << "if(WIN32)\n"
			   << "  add_executable(" << cfg.identifier << " WIN32 ${APP_SOURCES} " << relUpPosix << cfg.identifier << ".rc)\n"
			   << "  target_compile_options(" << cfg.identifier << " PRIVATE /W4 /utf-8 /bigobj)\n"
			   << "else()\n"
			   << "  add_executable(" << cfg.identifier << " ${APP_SOURCES})\n"
			   << "  target_compile_options(" << cfg.identifier << " PRIVATE -Wall -Wextra)\n"
			   << "endif()\n\n"
			   << "target_include_directories(" << cfg.identifier << " PRIVATE " << relUpPosix << "include ${APP_EXTRA_INCLUDES})\n"
			   << "target_link_libraries(" << cfg.identifier << " PRIVATE ${wxWidgets_LIBRARIES} ${APP_EXTRA_LIBS} Threads::Threads ${CMAKE_DL_LIBS})\n";
			if (!res.defines.empty()) {
				ss << "target_compile_definitions(" << cfg.identifier << " PRIVATE";
				for (const auto& d : res.defines) ss << " " << d;
				ss << ")\n";
			}
			if (cfg.includeDemoProject) {
				ss << "\n# Companion non-strict demo target (libsDemo in src_demo/)\n"
				   << "set(LIBSDEMO_SOURCES\n"
				   << "  " << relUpPosix << "src_demo/LibsDemoApp.cpp\n"
				   << "  " << relUpPosix << "src/HashUtils.cpp\n"
				   << "  " << relUpPosix << "src/HexUtils.cpp\n"
				   << "  " << relUpPosix << "src/TextUtils.cpp\n"
				   << "  " << relUpPosix << "src/TimeUtils.cpp\n"
				   << ")\n"
				   << "if(WIN32)\n"
				   << "  add_executable(libsDemo WIN32 ${LIBSDEMO_SOURCES} " << relUpPosix << cfg.identifier << ".rc)\n"
				   << "else()\n"
				   << "  add_executable(libsDemo ${LIBSDEMO_SOURCES})\n"
				   << "endif()\n"
				   << "target_include_directories(libsDemo PRIVATE " << relUpPosix << "include " << relUpPosix << "src_demo ${APP_EXTRA_INCLUDES})\n"
				   << "target_link_libraries(libsDemo PRIVATE ${wxWidgets_LIBRARIES} ${APP_EXTRA_LIBS} Threads::Threads ${CMAKE_DL_LIBS})\n";
				if (!res.defines.empty()) {
					ss << "target_compile_definitions(libsDemo PRIVATE";
					for (const auto& d : res.defines) ss << " " << d;
					ss << ")\n";
				}
			}
			return ss.str();
		}

		std::string buildCMakePresets(const ProjectConfig& cfg, bool hasWin, bool hasLin, bool hasMac) {
			Json::Writer w;
			w.beginObject();
			w.key("version").num(3);
			w.key("configurePresets").beginArray();
			if (hasWin) {
				w.beginObject();
				w.key("name").str("windows-release");
				w.key("binaryDir").str("${sourceDir}/build/win-release");
				w.key("cacheVariables").beginObject().key("CMAKE_BUILD_TYPE").str("Release").endObject();
				w.endObject();
			}
			if (hasLin) {
				w.beginObject();
				w.key("name").str("linux-debug");
				w.key("binaryDir").str("${sourceDir}/build/linux-debug");
				w.key("cacheVariables").beginObject().key("CMAKE_BUILD_TYPE").str("Debug").endObject();
				w.endObject();
			}
			if (hasMac) {
				w.beginObject();
				w.key("name").str("macos-release");
				w.key("binaryDir").str("${sourceDir}/build/macos-release");
				w.key("cacheVariables").beginObject().key("CMAKE_BUILD_TYPE").str("Release").endObject();
				w.endObject();
			}
			w.endArray();
			w.key("buildPresets").beginArray();
			if (hasWin) w.beginObject().key("name").str(cfg.identifier + "-win").key("configurePreset").str("windows-release").endObject();
			if (hasLin) w.beginObject().key("name").str(cfg.identifier + "-linux").key("configurePreset").str("linux-debug").endObject();
			if (hasMac) w.beginObject().key("name").str(cfg.identifier + "-macos").key("configurePreset").str("macos-release").endObject();
			w.endArray();
			w.endObject();
			return w.text() + "\n";
		}

		std::string buildCodeBlocksCbp(const ProjectConfig& cfg, const Resolution& res, const Catalog& catalog,
			const std::vector<std::string>& sources, bool isWindows, const std::string& relUpPosix) {
			std::ostringstream ss;
			ss << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\" ?>\n"
			   << "<CodeBlocks_project_file>\n  <FileVersion major=\"1\" minor=\"6\" />\n  <Project>\n"
			   << "    <Option title=\"" << cfg.identifier << "\" />\n"
			   << "    <Option compiler=\"gcc\" />\n    <Build>\n"
			   << "      <Target title=\"Debug\">\n"
			   << "        <Option output=\"" << relUpPosix << "Builds/Debug/" << cfg.identifier << "\" prefix_auto=\"1\" extension_auto=\"1\" />\n"
			   << "        <Option type=\"0\" />\n        <Compiler><Add option=\"-g\" /></Compiler>\n"
			   << "      </Target>\n"
			   << "      <Target title=\"Release\">\n"
			   << "        <Option output=\"" << relUpPosix << "Builds/Release/" << cfg.identifier << "\" prefix_auto=\"1\" extension_auto=\"1\" />\n"
			   << "        <Option type=\"0\" />\n        <Compiler><Add option=\"-O2\" /></Compiler>\n"
			   << "      </Target>\n    </Build>\n    <Compiler>\n"
			   << "      <Add option=\"-std=c++20\" />\n      <Add option=\"-Wall\" />\n"
			   << "      <Add directory=\"" << relUpPosix << "include\" />\n";
			for (const auto& libId : res.libraries) {
				const Library* lib = catalog.library(libId);
				if (lib && !lib->envVar.empty()) {
					ss << "      <Add directory=\"$(" << lib->envVar << ")/include\" />\n";
				}
			}
			for (const auto& d : res.defines) ss << "      <Add option=\"-D" << d << "\" />\n";
			if (!isWindows) ss << "      <Add option=\"`wx-config --cxxflags`\" />\n";
			ss << "    </Compiler>\n    <Linker>\n";
			for (const auto& libId : res.libraries) {
				const Library* lib = catalog.library(libId);
				if (lib && !lib->envVar.empty()) {
					ss << "      <Add directory=\"$(" << lib->envVar << ")/lib\" />\n";
				}
			}
			if (!isWindows) ss << "      <Add option=\"`wx-config --libs`\" />\n";
			ss << "    </Linker>\n";
			for (const auto& s : sources) ss << "    <Unit filename=\"" << relUpPosix << s << "\" />\n";
			ss << "  </Project>\n</CodeBlocks_project_file>\n";
			return ss.str();
		}

		std::string buildVSCodeCodeWorkspace(const ProjectConfig& cfg, const std::string& osName, const std::string& relToRootPosix) {
			std::ostringstream ss;
			ss << "{\n"
			   << "  \"folders\": [\n"
			   << "    { \"name\": \"" << cfg.appName << " (" << osName << ")\", \"path\": \"" << (relToRootPosix.empty() ? "." : relToRootPosix) << "\" }\n"
			   << "  ],\n"
			   << "  \"settings\": {\n"
			   << "    \"cmake.sourceDirectory\": \"${workspaceFolder}\",\n"
			   << "    \"C_Cpp.default.cppStandard\": \"c++20\",\n"
			   << "    \"C_Cpp.default.includePath\": [\"${workspaceFolder}/include/**\"]\n"
			   << "  }\n"
			   << "}\n";
			return ss.str();
		}

		std::string buildWorkflowYml(const ProjectConfig& cfg, bool hasWin, bool hasLin, bool hasMac, bool hasVS, const std::string& vsPrefix) {
			std::ostringstream ss;
			ss << "name: Build\non: [push, pull_request]\njobs:\n";
			if (hasWin) {
				const std::string slnPath = vsPrefix + cfg.identifier + ".sln";
				ss << "  windows:\n    runs-on: windows-latest\n    steps:\n"
				   << "      - uses: actions/checkout@v4\n";
				if (hasVS) {
					ss << "      - uses: microsoft/setup-msbuild@v2\n"
					   << "      - name: Build Release x64\n"
					   << "        run: msbuild " << slnPath << " /p:Configuration=Release /p:Platform=x64 /m\n";
				}
				else {
					ss << "      - name: Configure & Build\n"
					   << "        run: cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build\n";
				}
			}
			if (hasLin) {
				ss << "  linux:\n    runs-on: ubuntu-latest\n    steps:\n"
				   << "      - uses: actions/checkout@v4\n"
				   << "      - name: Install wxWidgets\n"
				   << "        run: sudo apt-get update && sudo apt-get install -y libwxgtk3.2-dev cmake\n"
				   << "      - name: Build\n"
				   << "        run: cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j\n";
			}
			if (hasMac) {
				ss << "  macos:\n    runs-on: macos-latest\n    steps:\n"
				   << "      - uses: actions/checkout@v4\n"
				   << "      - name: Install wxWidgets\n"
				   << "        run: brew install wxwidgets cmake\n"
				   << "      - name: Build\n"
				   << "        run: cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j\n";
			}
			return ss.str();
		}

	} // namespace

	const std::vector<BuildTarget>& AllBuildTargets() {
		static const std::vector<BuildTarget> all = {
			{ "Debug",       "x64"   },
			{ "Release",     "x64"   },
			{ "Debug_DLL",   "x64"   },
			{ "Release_DLL", "x64"   },
			{ "Debug",       "Win32" },
			{ "Release",     "Win32" },
			{ "Debug_DLL",   "Win32" },
			{ "Release_DLL", "Win32" },
		};
		return all;
	}

	GenerateReport Generate(const Catalog& catalog, const std::string& creatorRoot, const ProjectConfig& cfg) {
		GenerateReport rep;
		if (cfg.appName.empty()) rep.errors.push_back("application name cannot be empty");
		if (!isValidIdentifier(cfg.identifier))
			rep.errors.push_back("identifier must start with a letter/_ and contain only letters, digits, or '_'");
		if (cfg.destination.empty()) rep.errors.push_back("destination folder cannot be empty");

		const fs::path skelDir = fs::path(creatorRoot) / "skeleton";
		std::error_code ec;
		if (!fs::is_directory(skelDir, ec))
			rep.errors.push_back("skeleton folder not found under '" + creatorRoot + "'");

		const auto& builds = cfg.builds.empty() ? AllBuildTargets() : cfg.builds;
		bool hasStatic = false;
		std::set<std::string> keptKeys;
		for (const auto& bt : builds) {
			keptKeys.insert(bt.config + "|" + bt.platform);
			if (bt.config == "Debug" || bt.config == "Release") hasStatic = true;
		}

		ResolveRequest rreq;
		rreq.modules = cfg.modules.empty() ? DefaultSelection(catalog) : cfg.modules;
		rreq.appLicense = cfg.licenseSpdx;
		rreq.staticLink = hasStatic;
		rep.resolution = Resolve(catalog, rreq);
		rep.resolution.licenses.clear();
		for (const auto& libId : rep.resolution.libraries) {
			const Library* lib = catalog.library(libId);
			if (!lib) continue;
			std::string lm = lib->defaultLink;
			if (auto dit = cfg.deps.find(libId); dit != cfg.deps.end() && !dit->second.linkMode.empty() && dit->second.linkMode != "default")
				lm = dit->second.linkMode;
			const bool libStatic = (lm == "dynamic") ? false : (lm == "static" ? true : hasStatic);
			auto issues = CheckLicense(cfg.licenseSpdx, libId, lib->license, libStatic);
			rep.resolution.licenses.insert(rep.resolution.licenses.end(), issues.begin(), issues.end());
		}
		for (const auto& e : rep.resolution.errors) rep.errors.push_back(e);
		for (const auto& li : rep.resolution.licenses) {
			if (li.level == LicenseIssue::Level::Error) rep.errors.push_back(li.library + ": " + li.message);
			else rep.warnings.push_back(li.library + ": " + li.message);
		}
		if (!rep.errors.empty()) return rep;

		if (catalog.library("wxwidgets") &&
			std::find(rep.resolution.libraries.begin(), rep.resolution.libraries.end(), "wxwidgets") == rep.resolution.libraries.end()) {
			rep.resolution.libraries.insert(rep.resolution.libraries.begin(), "wxwidgets");
		}
		bool hasWin32Build = false;
		for (const auto& bt : builds) {
			if (bt.platform == "Win32") { hasWin32Build = true; break; }
		}
		if (hasWin32Build) {
			for (const auto& libId : rep.resolution.libraries) {
				if (const Library* lib = catalog.library(libId); lib && lib->x64Only) {
					rep.warnings.push_back(libId + ": x64-only library will be omitted from 32-bit (Win32) builds.");
				}
			}
		}

		const std::string newProjGuid = randomGuidUpper();
		const std::string demoProjGuid = randomGuidUpper();
		const std::string newSlnGuid = randomGuidUpper();
		const std::string holder = cfg.holder.empty() ? cfg.author : cfg.holder;
		const std::string copyrightLine = "Copyright (C) " + cfg.year + " " + holder;
		const std::string instEnv = cfg.installerEnvVar.empty() ? "WXAPPTEMPLATE_KIT" : cfg.installerEnvVar;
		const std::string instFolder = cfg.installerKitFolder.empty() ? "wxAppTemplateKit" : cfg.installerKitFolder;
		const fs::path destRoot(cfg.destination);

		// Build env var setup hints (only for EnvVarSet).
		for (const auto& libId : rep.resolution.libraries) {
			const Library* lib = catalog.library(libId);
			if (!lib) continue;
			auto it = cfg.deps.find(libId);
			const DepSetting ds = (it != cfg.deps.end()) ? it->second : DepSetting{};
			const std::string envVar = ds.envVar.empty() ? lib->envVar : ds.envVar;
			const std::string folder = ds.folder.empty() ? lib->folder : ds.folder;
			if (ds.mode == ProvideMode::EnvVarSet && !envVar.empty()) {
				const std::string target = !ds.sourcePath.empty()
					? ds.sourcePath
					: (ds.sharedRoot.empty()
						? (destRoot / "dependencies" / folder).string()
						: (fs::path(ds.sharedRoot) / folder).string());
				if (ds.machineScope) {
					rep.envCommands.push_back("setx " + envVar + " \"" + target + "\" /M  # requires Administrator");
					rep.warnings.push_back(envVar + ": machine-wide environment variable requires Administrator rights");
				}
				else {
					rep.envCommands.push_back("setx " + envVar + " \"" + target + "\"");
				}
			}
		}

		std::set<std::string> osSet(cfg.targetOS.begin(), cfg.targetOS.end());
		if (osSet.empty()) osSet.insert("windows");
		const bool hasWin = osSet.count("windows") > 0;
		const bool hasLin = osSet.count("linux") > 0;
		const bool hasMac = osSet.count("macos") > 0;
		const bool multiOS = (osSet.size() > 1);

		std::set<std::string> ideSet(cfg.ides.begin(), cfg.ides.end());
		if (ideSet.empty()) ideSet.insert("vs");
		const bool hasVS = ideSet.count("vs") > 0 && hasWin;
		const bool hasVSCode = ideSet.count("vscode") > 0;
		const bool hasCB = ideSet.count("codeblocks") > 0;
		const bool hasCMake = ideSet.count("cmake") > 0 || hasVSCode;
		const bool multiIde = (ideSet.size() > 1 || multiOS);

		// When multiIde or multiOS: place all IDE files under projects/<win|lin|mac>/<vs|vscode|codeblocks|cmake>/.
		// When single OS + single IDE: place at root.
		const std::string vsPrefix = !hasVS ? "" : (multiIde ? "projects/win/vs/" : "");
		const std::string vsRelUpWin = multiIde ? "..\\..\\..\\" : "";

		std::vector<std::string> moduleFiles;
		std::vector<std::string> cppSources;
		for (const auto& modId : rep.resolution.modules) {
			const Module* mod = catalog.module(modId);
			if (!mod) continue;
			for (const auto& f : mod->files) {
				moduleFiles.push_back(f);
				if (f.rfind("src/", 0) == 0 && f.size() > 4 && f.substr(f.size() - 4) == ".cpp")
					cppSources.push_back(f);
			}
		}

		std::string savedMainVcxprojContent;

		// Enumerate and copy/transform skeleton files.
		for (const auto& entry : fs::recursive_directory_iterator(skelDir, ec)) {
			if (entry.is_directory()) continue;
			const fs::path rel = fs::relative(entry.path(), skelDir, ec);
			if (shouldSkipSkeletonPath(rel, cfg.includeInstaller)) continue;

			std::string relStr = rel.generic_string();
			relStr = replaceAll(relStr, "TemplateApp", cfg.identifier);
			relStr = replaceAll(relStr, "__INSTALLER_KIT_FOLDER__", instFolder);

			const bool isVsFile = (relStr == cfg.identifier + ".sln" ||
				relStr == cfg.identifier + ".vcxproj" ||
				relStr == cfg.identifier + ".vcxproj.filters");
			if (isVsFile && !hasVS) continue;
			if (isVsFile && !vsPrefix.empty()) relStr = vsPrefix + relStr;

			if (relStr.rfind("src/", 0) == 0 && relStr.size() > 4 && relStr.substr(relStr.size() - 4) == ".cpp")
				cppSources.push_back(relStr);

			const fs::path target = destRoot / relStr;
			rep.files.push_back(relStr);
			if (cfg.dryRun) continue;

			if (!isTextFile(entry.path())) {
				fs::create_directories(target.parent_path(), ec);
				fs::copy_file(entry.path(), target, fs::copy_options::overwrite_existing, ec);
				if (ec) rep.errors.push_back("copy failed: " + relStr);
				continue;
			}

			std::string content;
			if (!readAll(entry.path(), content)) {
				rep.errors.push_back("read failed: " + relStr);
				continue;
			}
			content = replaceAll(content, "Template App", cfg.appName);
			content = replaceAll(content, "TemplateApp", cfg.identifier);
			content = replaceAll(content, "Copyright (C) 2026 Fation Coga", copyrightLine);
			content = replaceAll(content, kOldProjectGuid, newProjGuid);
			content = replaceAll(content, kOldSolutionGuid, newSlnGuid);
			content = replaceAll(content, "__INSTALLER_ENV_VAR__", instEnv);
			content = replaceAll(content, "__INSTALLER_KIT_FOLDER__", instFolder);

			if (relStr == "include/AppInfo.h") {
				setAppInfoField(content, "kDescription", cfg.description);
				setAppInfoField(content, "kTagline", "");
				setAppInfoField(content, "kAuthor", cfg.author);
				setAppInfoField(content, "kContact", cfg.contact);
				setAppInfoField(content, "kWebsite", cfg.website);
				setAppInfoField(content, "kIssues", cfg.issues);
				setAppInfoField(content, "kDeveloperPage", cfg.developerPage);
				setAppInfoField(content, "kCopyright", copyrightLine);
				setAppInfoField(content, "kLicense", licenseDisplayName(cfg.licenseSpdx));
				setAppInfoField(content, "kLicensePath", cfg.website.empty() ? "" : ("/blob/" + cfg.branch + "/LICENSE.md"));
			}
			else if (relStr == vsPrefix + cfg.identifier + ".sln") {
				content = pruneSln(content, keptKeys);
				if (cfg.includeDemoProject) {
					content = injectDemoProjectIntoSln(content, demoProjGuid, keptKeys);
				}
			}
			else if (relStr == vsPrefix + cfg.identifier + ".vcxproj") {
				content = pruneVcxproj(content, keptKeys);
				content = injectModuleFilesIntoVcxproj(content, moduleFiles);
				if (!vsRelUpWin.empty()) content = adjustVcxprojForSubdir(content, vsRelUpWin);
				savedMainVcxprojContent = content;
			}
			else if (relStr == vsPrefix + cfg.identifier + ".vcxproj.filters") {
				content = injectModuleFilesIntoFilters(content, moduleFiles);
				if (!vsRelUpWin.empty()) content = adjustVcxprojForSubdir(content, vsRelUpWin);
			}
			else if (relStr == "art/make-icon.ps1" && (!cfg.iconTop.empty() || !cfg.iconBottom.empty())) {
				const std::string topWord = cfg.iconTop.empty() ? "APP" : replaceAll(cfg.iconTop, "'", "''");
				const std::string botWord = replaceAll(cfg.iconBottom, "'", "''");
				content = replaceAll(content, "[string]$Top = 'TEMP'", "[string]$Top = '" + topWord + "'");
				content = replaceAll(content, "[string]$Bottom = 'LATE'", "[string]$Bottom = '" + botWord + "'");
			}
			else if (relStr == ".gitignore" && !cfg.extraGitignore.empty()) {
				content += "\n# Project-specific\n";
				for (const auto& pat : cfg.extraGitignore) content += pat + "\n";
				content += "dependencies/*/\n";
			}

			if (!writeAll(target, content)) rep.errors.push_back("write failed: " + relStr);
		}
		std::sort(cppSources.begin(), cppSources.end());
		cppSources.erase(std::unique(cppSources.begin(), cppSources.end()), cppSources.end());

		// Generated project files: LICENSE.md, Directory.Build.props, THIRD-PARTY-NOTICES.md, lock, fetch-deps.
		auto emit = [&](const std::string& relStr, const std::string& body) {
			rep.files.push_back(relStr);
			if (!cfg.dryRun && !writeAll(destRoot / relStr, body))
				rep.errors.push_back("write failed: " + relStr);
		};
		emit("LICENSE.md", buildLicenseFile(cfg));
		emit("NOTICE", buildNoticeFile(cfg));
		if (hasVS) {
			emit(vsPrefix + "Directory.Build.props", buildDirectoryBuildProps(catalog, rep.resolution, cfg, vsRelUpWin));
			emit(vsPrefix + "Directory.Build.targets", buildDirectoryBuildTargets(catalog, rep.resolution, cfg));
			if (needsGrpcIsolation(rep.resolution)) {
				emit(vsPrefix + "GrpcBridge.vcxproj", buildGrpcBridgeVcxproj(vsRelUpWin));
				emit("src_grpc/GrpcBridge.cpp", buildGrpcBridgeCpp());
			}
			if (cfg.includeDemoProject) {
				emit(vsPrefix + "libsDemo.vcxproj",
					buildLibsDemoVcxproj(savedMainVcxprojContent, cfg.identifier, cfg.appName, newProjGuid, demoProjGuid, vsRelUpWin));
				emit(vsPrefix + "libsDemo.vcxproj.filters", buildLibsDemoFilters(vsRelUpWin));
			}
		}
		if (cfg.includeDemoProject) {
			emit("src_demo/ModuleDemos.h", buildSrcDemoModuleDemosH());
			emit("src_demo/LibsDemoApp.cpp", buildSrcDemoAppCpp(cfg));
		}
		emit("THIRD-PARTY-NOTICES.md", buildNoticesMd(catalog, rep.resolution));
		emit("wxappcreator.lock", buildLockJson(rep.resolution, cfg));
		emit("tools/fetch-deps.ps1", buildFetchDepsPs1(catalog, rep.resolution, cfg));
		emit("include/ThemeDefaults.h",
			"#pragma once\n"
			"namespace ThemeDefaults {\n"
			"\tinline constexpr const char* kTheme = \"" + escapeCppString(cfg.theme) + "\";\n"
			"\tinline constexpr const char* kAccentHex = \"" + escapeCppString(cfg.accentHex) + "\";\n"
			"}\n");
		emit("include/GeneratedDependencies.h", buildGeneratedDependenciesH(catalog, rep.resolution));
		emit("include/ModuleShowcaseTabs.h", buildModuleShowcaseTabsH());
		emit(".editorconfig",
			"root = true\n\n[*]\ncharset = utf-8\nend_of_line = crlf\ninsert_final_newline = true\n"
			"indent_style = tab\nindent_size = 4\n");
		emit(".github/workflows/build.yml", buildWorkflowYml(cfg, hasWin, hasLin, hasMac, hasVS, vsPrefix));
#ifdef _WIN32
		if (!cfg.dryRun && (!cfg.iconTop.empty() || !cfg.iconBottom.empty())) {
			const fs::path iconScript = destRoot / "art" / "make-icon.ps1";
			if (fs::is_regular_file(iconScript)) {
				auto toW = [](const std::string& s) { return std::wstring(s.begin(), s.end()); };
				const std::string topWord = cfg.iconTop.empty() ? "APP" : cfg.iconTop;
				std::wstring cmd = L"powershell.exe -NoProfile -ExecutionPolicy Bypass -File \"" + iconScript.wstring() +
					L"\" -Top \"" + toW(topWord) + L"\" -Bottom \"" + toW(cfg.iconBottom) +
					L"\" -OutDir \"" + (destRoot / "art").wstring() + L"\"";
				STARTUPINFOW si{};
				si.cb = sizeof(si);
				PROCESS_INFORMATION pi{};
				if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
					WaitForSingleObject(pi.hProcess, 15000);
					CloseHandle(pi.hThread);
					CloseHandle(pi.hProcess);
				}
			}
		}
#endif

		if (multiIde || hasCMake || hasCB) {
			std::ostringstream srcTxt;
			for (const auto& s : cppSources) srcTxt << s << "\n";
			emit("src/sources.txt", srcTxt.str());
		}
		if (hasCMake) {
			emit("CMakeLists.txt", buildCMakeLists(cfg, rep.resolution, catalog, cppSources, ""));
			emit("CMakePresets.json", buildCMakePresets(cfg, hasWin, hasLin, hasMac));
			if (multiIde) {
				if (hasWin) emit("projects/win/cmake/CMakeLists.txt", buildCMakeLists(cfg, rep.resolution, catalog, cppSources, "../../../"));
				if (hasLin) emit("projects/lin/cmake/CMakeLists.txt", buildCMakeLists(cfg, rep.resolution, catalog, cppSources, "../../../"));
				if (hasMac) emit("projects/mac/cmake/CMakeLists.txt", buildCMakeLists(cfg, rep.resolution, catalog, cppSources, "../../../"));
			}
		}
		if (hasVSCode) {
			const std::string tasksJson =
				"{\n  \"version\": \"2.0.0\",\n  \"tasks\": [\n    {\n      \"label\": \"CMake Build\",\n"
				"      \"type\": \"shell\",\n      \"command\": \"cmake -S . -B build -DCMAKE_EXPORT_COMPILE_COMMANDS=ON && cmake --build build --parallel\",\n"
				"      \"linux\": {\n"
				"        \"command\": \"[ -f \\\"$HOME/.config/wxAppCreator/env.sh\\\" ] && . \\\"$HOME/.config/wxAppCreator/env.sh\\\"; cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON && cmake --build build -j\"\n"
				"      },\n"
				"      \"group\": { \"kind\": \"build\", \"isDefault\": true }\n    }\n  ]\n}\n";
			std::ostringstream cppProps;
			cppProps << "{\n  \"version\": 4,\n  \"configurations\": [\n    {\n      \"name\": \"Default\",\n"
			         << "      \"includePath\": [\n        \"${workspaceFolder}/include/**\"";
			for (const auto& libId : rep.resolution.libraries) {
				const Library* lib = catalog.library(libId);
				if (lib && !lib->envVar.empty()) {
					cppProps << ",\n        \"${env:" << lib->envVar << "}/include/**\"";
				}
			}
			cppProps << "\n      ],\n      \"defines\": [";
			bool firstDef = true;
			for (const auto& d : rep.resolution.defines) {
				if (!firstDef) cppProps << ", ";
				cppProps << "\"" << d << "\"";
				firstDef = false;
			}
			cppProps << "],\n      \"compileCommands\": \"${workspaceFolder}/build/compile_commands.json\",\n"
			         << "      \"cppStandard\": \"c++20\"\n    }\n  ]\n}\n";
			const std::string cppPropsJson = cppProps.str();
			std::ostringstream launchSs;
			launchSs << "{\n  \"version\": \"0.2.0\",\n  \"configurations\": [\n    {\n      \"name\": \"Run " << cfg.identifier << "\",\n"
			         << "      \"type\": \"cppdbg\",\n      \"request\": \"launch\",\n"
			         << "      \"program\": \"${workspaceFolder}/build/" << cfg.identifier << "\",\n"
			         << "      \"cwd\": \"${workspaceFolder}\",\n"
			         << "      \"preLaunchTask\": \"CMake Build\"\n    }";
			if (cfg.includeDemoProject) {
				launchSs << ",\n    {\n      \"name\": \"Run libsDemo\",\n"
				         << "      \"type\": \"cppdbg\",\n      \"request\": \"launch\",\n"
				         << "      \"program\": \"${workspaceFolder}/build/libsDemo\",\n"
				         << "      \"cwd\": \"${workspaceFolder}\",\n"
				         << "      \"preLaunchTask\": \"CMake Build\"\n    }";
			}
			launchSs << "\n  ]\n}\n";
			const std::string launchJson = launchSs.str();
			emit(".vscode/tasks.json", tasksJson);
			emit(".vscode/c_cpp_properties.json", cppPropsJson);
			emit(".vscode/launch.json", launchJson);
			if (multiIde) {
				auto emitOsVSCode = [&](const std::string& osShort, const std::string& osLabel) {
					emit("projects/" + osShort + "/vscode/" + cfg.identifier + ".code-workspace", buildVSCodeCodeWorkspace(cfg, osLabel, "../../.."));
					emit("projects/" + osShort + "/vscode/.vscode/tasks.json", tasksJson);
					emit("projects/" + osShort + "/vscode/.vscode/c_cpp_properties.json", cppPropsJson);
					emit("projects/" + osShort + "/vscode/.vscode/launch.json", launchJson);
				};
				if (hasWin) emitOsVSCode("win", "Windows");
				if (hasLin) emitOsVSCode("lin", "Linux");
				if (hasMac) emitOsVSCode("mac", "macOS");
			}
		}
		if (hasCB) {
			if (multiIde) {
				if (hasWin) emit("projects/win/codeblocks/" + cfg.identifier + ".cbp", buildCodeBlocksCbp(cfg, rep.resolution, catalog, cppSources, true, "../../../"));
				if (hasLin) emit("projects/lin/codeblocks/" + cfg.identifier + ".cbp", buildCodeBlocksCbp(cfg, rep.resolution, catalog, cppSources, false, "../../../"));
				if (hasMac) emit("projects/mac/codeblocks/" + cfg.identifier + ".cbp", buildCodeBlocksCbp(cfg, rep.resolution, catalog, cppSources, false, "../../../"));
			}
			else {
				if (hasWin) emit(cfg.identifier + ".cbp", buildCodeBlocksCbp(cfg, rep.resolution, catalog, cppSources, true, ""));
				if (hasLin) emit(cfg.identifier + ".cbp", buildCodeBlocksCbp(cfg, rep.resolution, catalog, cppSources, false, ""));
				if (hasMac) emit(cfg.identifier + ".cbp", buildCodeBlocksCbp(cfg, rep.resolution, catalog, cppSources, false, ""));
			}
		}

		if (!rep.envCommands.empty()) {
			std::ostringstream envPs1;
			envPs1 << "# Generated by wxAppCreator\n"
			       << "$ErrorActionPreference = 'Stop'\n";
			for (const auto& libId : rep.resolution.libraries) {
				const Library* lib = catalog.library(libId);
				if (!lib) continue;
				auto it = cfg.deps.find(libId);
				const DepSetting ds = (it != cfg.deps.end()) ? it->second : DepSetting{};
				const std::string envVar = ds.envVar.empty() ? lib->envVar : ds.envVar;
				const std::string folder = ds.folder.empty() ? lib->folder : ds.folder;
				if (ds.mode != ProvideMode::EnvVarSet || envVar.empty()) continue;
				const std::string target = !ds.sourcePath.empty()
					? ds.sourcePath
					: (ds.sharedRoot.empty()
						? (destRoot / "dependencies" / folder).string()
						: (fs::path(ds.sharedRoot) / folder).string());
				const char* scope = ds.machineScope ? "Machine" : "User";
				if (ds.machineScope) {
					envPs1 << "# WARNING: Machine scope requires an Administrator PowerShell prompt\n";
				}
				envPs1 << "[Environment]::SetEnvironmentVariable('" << envVar << "', '" << target << "', '" << scope << "')\n";
			}
			emit("tools/setup-env.ps1", envPs1.str());
		}

		// Copy libraries when Mode == Binaries or Sources.
		for (const auto& libId : rep.resolution.libraries) {
			const Library* lib = catalog.library(libId);
			if (!lib) continue;
			auto it = cfg.deps.find(libId);
			if (it == cfg.deps.end()) continue;
			const DepSetting& ds = it->second;
			if (ds.mode != ProvideMode::Binaries && ds.mode != ProvideMode::Sources) continue;
			const DoctorEntry doc = VerifyLibrary(catalog, libId, ds);
			if (!doc.found) {
				rep.warnings.push_back(libId + ": source folder not found for copying (" +
					(doc.value.empty() ? "unset" : doc.value) + ")");
				continue;
			}
			const std::string folder = ds.folder.empty() ? lib->folder : ds.folder;
			const fs::path dstBase = ds.sharedRoot.empty()
				? (destRoot / "dependencies" / folder)
				: (fs::path(ds.sharedRoot) / folder);
			rep.files.push_back("dependencies/" + folder + "/ (" + std::to_string(doc.fileCount) + " files)");
			if (!cfg.dryRun) {
				fs::create_directories(dstBase, ec);
				fs::copy(fs::path(doc.value), dstBase,
					fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
				if (ec) rep.errors.push_back("failed copying library '" + libId + "': " + ec.message());
			}
		}

		for (const auto& lang : cfg.languages) {
			if (lang == "en" || lang == "it") continue;
			emit("languages/language-" + lang + ".xml",
				"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<language code=\"" + lang + "\">\n</language>\n");
		}

		// Copy module files when present.
		for (const auto& modId : rep.resolution.modules) {
			const Module* mod = catalog.module(modId);
			if (!mod || mod->folder.empty()) continue;
			for (const auto& f : mod->files) {
				const fs::path src = fs::path(mod->folder) / f;
				if (!fs::is_regular_file(src, ec)) continue;
				rep.files.push_back(f);
				if (!cfg.dryRun) {
					fs::create_directories((destRoot / f).parent_path(), ec);
					fs::copy_file(src, destRoot / f, fs::copy_options::overwrite_existing, ec);
				}
			}
		}

		rep.ok = rep.errors.empty();
		return rep;
	}

	GenerateReport UpgradeProject(const Catalog& catalog, const std::string& creatorRoot,
		const std::string& projectDir, bool dryRun) {
		(void)creatorRoot;
		GenerateReport rep;
		const fs::path root(projectDir);
		const fs::path lockPath = root / "wxappcreator.lock";
		std::string lockText;
		if (!readAll(lockPath, lockText)) {
			rep.errors.push_back("wxappcreator.lock not found in '" + projectDir + "'");
			return rep;
		}
		Json::Value lock;
		if (!Json::parse(lockText, lock) || !lock.isObject()) {
			rep.errors.push_back("invalid wxappcreator.lock");
			return rep;
		}

		ProjectConfig cfg;
		cfg.appName = lock["appName"].str();
		cfg.identifier = lock["identifier"].str();
		cfg.destination = projectDir;
		cfg.licenseSpdx = lock["license"].str("LicenseRef-Proprietary");
		cfg.theme = lock["theme"].str("system");
		cfg.accentHex = lock["accentHex"].str("#2563EB");
		if (lock["modules"].isArray()) {
			for (const auto& m : lock["modules"].a) {
				if (m.type == Json::Value::Type::String) cfg.modules.push_back(m.s);
			}
		}
		if (lock["languages"].isArray()) {
			for (const auto& l : lock["languages"].a) {
				if (l.type == Json::Value::Type::String) cfg.languages.push_back(l.s);
			}
		}

		ResolveRequest rreq;
		rreq.modules = cfg.modules;
		rreq.appLicense = cfg.licenseSpdx;
		rep.resolution = Resolve(catalog, rreq);
		for (const auto& e : rep.resolution.errors) rep.errors.push_back(e);
		if (!rep.errors.empty()) return rep;

		if (catalog.library("wxwidgets") &&
			std::find(rep.resolution.libraries.begin(), rep.resolution.libraries.end(), "wxwidgets") == rep.resolution.libraries.end()) {
			rep.resolution.libraries.insert(rep.resolution.libraries.begin(), "wxwidgets");
		}

		auto emit = [&](const std::string& relStr, const std::string& body) {
			rep.files.push_back(relStr);
			if (!dryRun && !writeAll(root / relStr, body))
				rep.errors.push_back("write failed: " + relStr);
		};
		std::error_code ec;
		std::string upVsPrefix;
		std::string upVsRelUpWin;
		if (fs::is_directory(root / "projects" / "win" / "vs", ec)) {
			upVsPrefix = "projects/win/vs/";
			upVsRelUpWin = "..\\..\\..\\";
		}
		else if (fs::is_directory(root / "windows" / "vs", ec)) {
			upVsPrefix = "windows/vs/";
			upVsRelUpWin = "..\\..\\";
		}
		else if (fs::is_directory(root / "winVS", ec)) {
			upVsPrefix = "winVS/";
			upVsRelUpWin = "..\\";
		}
		emit(upVsPrefix + "Directory.Build.props", buildDirectoryBuildProps(catalog, rep.resolution, cfg, upVsRelUpWin));
		emit(upVsPrefix + "Directory.Build.targets", buildDirectoryBuildTargets(catalog, rep.resolution, cfg));
		if (needsGrpcIsolation(rep.resolution)) {
			emit(upVsPrefix + "GrpcBridge.vcxproj", buildGrpcBridgeVcxproj(upVsRelUpWin));
			emit("src_grpc/GrpcBridge.cpp", buildGrpcBridgeCpp());
		}
		if (fs::is_regular_file(root / "src_demo" / "ModuleDemos.h", ec)) {
			emit("src_demo/ModuleDemos.h", buildSrcDemoModuleDemosH());
		}
		emit("THIRD-PARTY-NOTICES.md", buildNoticesMd(catalog, rep.resolution));
		emit("include/GeneratedDependencies.h", buildGeneratedDependenciesH(catalog, rep.resolution));
		emit("include/ModuleShowcaseTabs.h", buildModuleShowcaseTabsH());
		{
			auto hasAnyLib = [&](std::initializer_list<const char*> ids) {
				for (const char* id : ids) {
					if (std::find(rep.resolution.libraries.begin(), rep.resolution.libraries.end(), id) != rep.resolution.libraries.end())
						return true;
				}
				return false;
			};
			auto syncHeader = [&](const char* fileName) {
				std::string body;
				if (!creatorRoot.empty() && readAll(fs::path(creatorRoot) / "skeleton" / "include" / fileName, body)) {
					emit(std::string("include/") + fileName, body);
				}
			};
			if (hasAnyLib({ "openxlsx", "libxls" })) syncHeader("ExcelShowcasePanel.h");
			if (hasAnyLib({ "wxgraph" })) syncHeader("LiveTrendShowcasePanel.h");
			if (hasAnyLib({ "muparser", "exprtk", "eigen", "pocketfft", "kissfft", "spectra", "glm" })) syncHeader("MathShowcasePanel.h");
			if (hasAnyLib({ "boost" })) syncHeader("BoostShowcasePanel.h");
			if (hasAnyLib({ "zlib", "zstd", "minizip", "bit7z", "nlohmann_json", "yyjson", "pugixml", "fmt", "spdlog" })) syncHeader("ArchivesFormatsShowcasePanel.h");
			if (hasAnyLib({ "libpng", "libjpeg", "stb", "freetype" })) syncHeader("ImagingShowcasePanel.h");
			if (hasAnyLib({ "capstone", "nanomodbus", "libcurl" })) syncHeader("DisasmProtocolsShowcasePanel.h");
			if (hasAnyLib({ "llama_cpp", "whisper_cpp", "onnxruntime", "opencv", "hnswlib", "usearch", "mlpack" })) syncHeader("AiMlShowcasePanel.h");
			if (hasAnyLib({ "opencv", "tesseract" })) syncHeader("OpenCvShowcasePanel.h");
			if (hasAnyLib({ "duckdb", "lmdb", "rocksdb", "protobuf", "flatbuffers", "tomlplusplus", "yaml_cpp" })) syncHeader("DataDbShowcasePanel.h");
			if (hasAnyLib({ "cpp_httplib", "nng", "zeromq", "ixwebsocket", "paho_mqtt", "grpc" })) syncHeader("NetIpcShowcasePanel.h");
			if (hasAnyLib({ "taskflow", "onetbb", "abseil", "mimalloc", "cli11", "doctest", "nanobench", "wasmtime", "treesitter", "asmjit", "yara", "llvm" })) syncHeader("SystemsPerfShowcasePanel.h");
			if (hasAnyLib({ "sdl3", "imgui", "blend2d", "skia", "assimp", "jolt", "ceres", "nlopt", "opencascade", "cgal", "hdf5", "ffmpeg", "miniaudio", "glew", "freeglut", "glfw" })) syncHeader("CadPhysicsMediaShowcasePanel.h");
		}
		emit("tools/fetch-deps.ps1", buildFetchDepsPs1(catalog, rep.resolution, cfg));
		emit("wxappcreator.lock", buildLockJson(rep.resolution, cfg));

		for (const auto& modId : rep.resolution.modules) {
			const Module* mod = catalog.module(modId);
			if (!mod || mod->folder.empty()) continue;
			for (const auto& f : mod->files) {
				const fs::path src = fs::path(mod->folder) / f;
				if (!fs::is_regular_file(src, ec)) continue;
				rep.files.push_back(f);
				if (!dryRun) {
					fs::create_directories((root / f).parent_path(), ec);
					fs::copy_file(src, root / f, fs::copy_options::overwrite_existing, ec);
				}
			}
		}

		rep.ok = rep.errors.empty();
		return rep;
	}

	namespace {

		std::string lowerStr(std::string s) {
			for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			return s;
		}

		void probeLibLayout(const Library* lib, const fs::path& root, bool& hasInclude, bool& hasLib) {
			std::error_code ec;
			const std::string incRel = (lib && !lib->includeDir.empty()) ? lib->includeDir : "include";
			hasInclude = fs::is_directory(root / incRel, ec) || fs::is_directory(root / "include", ec)
				|| fs::is_directory(root / "x64" / "include", ec)
				|| fs::is_directory(root / "x86" / "include", ec)
				|| fs::is_directory(root / "Builds" / "include", ec)
				|| fs::is_directory(root / "build" / "include", ec)
				|| fs::is_directory(root / "boost", ec) || fs::is_directory(root / "Eigen", ec)
				|| fs::is_regular_file(root / "exprtk.hpp", ec)
				|| fs::is_directory(root / "shared", ec)
				|| fs::is_directory(root / "static", ec);
			hasLib = (lib && lib->libs.empty()) || fs::is_directory(root / "lib", ec)
				|| fs::is_directory(root / "x64", ec) || fs::is_directory(root / "x86", ec)
				|| fs::is_directory(root / "stage", ec)
				|| fs::is_directory(root / "Debug", ec) || fs::is_directory(root / "Release", ec)
				|| fs::is_directory(root / "Builds", ec) || fs::is_directory(root / "build", ec)
				|| fs::is_directory(root / "shared", ec) || fs::is_directory(root / "static", ec)
				|| fs::is_directory(root / "VS2025", ec) || fs::is_directory(root / "VS2022", ec)
				|| fs::is_directory(root / "VS2019", ec);
		}

		bool matchesLibAlias(const Library& lib, const std::string& folderLower) {
			if (folderLower == lowerStr(lib.folder) || folderLower == lowerStr(lib.id)) return true;
			if (lib.id == "wxwidgets" && folderLower.rfind("wxwidgets", 0) == 0) return true;
			if (lib.id == "boost" && (folderLower == "boost" || folderLower.rfind("boost_", 0) == 0 || folderLower.rfind("boost-", 0) == 0)) return true;
			if (lib.id == "serial" && (folderLower == "wjwwood_serial" || folderLower == "serial")) return true;
			if (lib.id == "lua" && (folderLower == "lua" || folderLower == "lua-5.4" || folderLower == "liblua" || folderLower == "lua_builder")) return true;
			if (lib.id == "sqlite3" && (folderLower == "sqlite3" || folderLower == "sqlite")) return true;
			if (lib.id == "libsodium" && (folderLower == "libsodium" || folderLower == "sodium")) return true;
			if (lib.id == "openxlsx" && (folderLower == "openxlsx" || folderLower == "openxlsx-nx")) return true;
			if (lib.id == "libxls" && (folderLower == "libxls" || folderLower == "xlsreader")) return true;
			if (lib.id == "muparser" && (folderLower == "muparser" || folderLower.rfind("muparser", 0) == 0)) return true;
			if (lib.id == "exprtk" && (folderLower == "exprtk" || folderLower.rfind("exprtk", 0) == 0)) return true;
			if (lib.id == "eigen" && (folderLower == "eigen" || folderLower == "eigen3" || folderLower.rfind("eigen-", 0) == 0)) return true;
			if (lib.id == "minizip" && (folderLower == "minizip" || folderLower == "minizip-ng")) return true;
			if (lib.id == "bit7z" && (folderLower == "bit7z" || folderLower == "7zip" || folderLower == "7-zip" || folderLower == "7z")) return true;
			if (lib.id == "libjpeg" && (folderLower == "libjpeg" || folderLower == "libjpeg-turbo" || folderLower == "jpeg")) return true;
			if (lib.id == "libcurl" && (folderLower == "libcurl" || folderLower == "curl")) return true;
			if (lib.id == "nlohmann_json" && (folderLower == "nlohmann_json" || folderLower == "nlohmann-json" || folderLower == "json")) return true;
			return false;
		}

		fs::path findSubfolderInBundle(const Library& lib, const fs::path& bundleRoot) {
			std::error_code ec;
			if (!fs::is_directory(bundleRoot, ec)) return {};
			auto isUsable = [&](const fs::path& candidate) {
				if (!fs::is_directory(candidate, ec)) return false;
				bool hasInc = false, hasLib = false;
				probeLibLayout(&lib, candidate, hasInc, hasLib);
				return hasInc || hasLib;
			};
			if (!lib.folder.empty()) {
				const fs::path exact = bundleRoot / lib.folder;
				if (isUsable(exact)) return exact;
			}
			// Check nested Builds/ folder (e.g. libLua\Lua_builder\Builds or lib.folder itself case-insensitively)
			for (const auto& entry : fs::directory_iterator(bundleRoot, fs::directory_options::skip_permission_denied, ec)) {
				if (ec) { ec.clear(); continue; }
				if (!entry.is_directory(ec)) continue;
				const std::string nameLow = lowerStr(entry.path().filename().string());
				if (matchesLibAlias(lib, nameLow) && isUsable(entry.path())) {
					return entry.path();
				}
			}
			return {};
		}

		std::string resolveEffectiveLibPath(const Library* lib, const std::string& libId, const DepSetting& ds, const std::string& envVar) {
			std::error_code ec;
			if (!ds.sourcePath.empty()) return ds.sourcePath;
			const std::string envVal = !envVar.empty() ? getEnvValue(envVar) : "";
			if (!envVal.empty() && fs::is_directory(envVal, ec)) return envVal;
			if (!ds.sharedRoot.empty()) {
				const std::string folder = !ds.folder.empty() ? ds.folder : (lib ? lib->folder : libId);
				const fs::path sub = fs::path(ds.sharedRoot) / folder;
				if (fs::is_directory(sub, ec)) return sub.string();
				if (lib) {
					const fs::path found = findSubfolderInBundle(*lib, fs::path(ds.sharedRoot));
					if (!found.empty()) return found.string();
				}
				return envVal.empty() ? sub.string() : envVal;
			}
			return envVal;
		}

	} // namespace

	DoctorEntry VerifyLibrary(const Catalog& catalog, const std::string& libId, const DepSetting& ds) {
		DoctorEntry entry;
		entry.libraryId = libId;
		const Library* lib = catalog.library(libId);
		entry.envVar = ds.envVar.empty() ? (lib ? lib->envVar : "") : ds.envVar;
		entry.value = resolveEffectiveLibPath(lib, libId, ds, entry.envVar);

		std::error_code ec;
		if (entry.value.empty() || !fs::is_directory(entry.value, ec)) {
			entry.found = false;
			entry.detail = entry.value.empty() ? "Path / env var not set" : ("Directory not found: " + entry.value);
			return entry;
		}
		entry.found = true;
		const fs::path root(entry.value);
		probeLibLayout(lib, root, entry.hasInclude, entry.hasLib);

		for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec);
		     it != fs::recursive_directory_iterator(); it.increment(ec)) {
			if (ec) { ec.clear(); continue; }
			if (it->is_regular_file(ec)) {
				++entry.fileCount;
				entry.totalBytes += it->file_size(ec);
			}
		}

		std::ostringstream ss;
		ss << "OK (" << (entry.hasInclude ? "include: yes" : "include: missing")
		   << ", " << (entry.hasLib ? "lib: yes" : "lib: missing")
		   << ", " << entry.fileCount << " files, "
		   << (entry.totalBytes / (1024 * 1024)) << " MB)";
		entry.detail = ss.str();
		return entry;
	}

	std::vector<DoctorEntry> CheckEnvironment(const Catalog& catalog, const ProjectConfig& cfg) {
		ResolveRequest req;
		req.modules = cfg.modules.empty() ? DefaultSelection(catalog) : cfg.modules;
		req.appLicense = cfg.licenseSpdx;
		Resolution res = Resolve(catalog, req);
		if (catalog.library("wxwidgets") &&
			std::find(res.libraries.begin(), res.libraries.end(), "wxwidgets") == res.libraries.end()) {
			res.libraries.insert(res.libraries.begin(), "wxwidgets");
		}
		std::vector<DoctorEntry> out;
		std::error_code ec;
		for (const auto& libId : res.libraries) {
			const Library* lib = catalog.library(libId);
			if (!lib) continue;
			DepSetting ds;
			if (auto it = cfg.deps.find(libId); it != cfg.deps.end()) ds = it->second;
			DoctorEntry entry;
			entry.libraryId = libId;
			entry.envVar = ds.envVar.empty() ? lib->envVar : ds.envVar;
			entry.value = resolveEffectiveLibPath(lib, libId, ds, entry.envVar);
			if (!entry.value.empty()) {
				entry.found = fs::is_directory(entry.value, ec);
				if (entry.found) {
					probeLibLayout(lib, fs::path(entry.value), entry.hasInclude, entry.hasLib);
				}
			}
			out.push_back(std::move(entry));
		}
		return out;
	}

	BinaryCopyEstimate EstimateBinaryCopy(const Catalog& catalog, const ProjectConfig& cfg) {
		BinaryCopyEstimate est;
		ResolveRequest req;
		req.modules = cfg.modules.empty() ? DefaultSelection(catalog) : cfg.modules;
		req.appLicense = cfg.licenseSpdx;
		Resolution res = Resolve(catalog, req);
		if (catalog.library("wxwidgets") &&
			std::find(res.libraries.begin(), res.libraries.end(), "wxwidgets") == res.libraries.end()) {
			res.libraries.insert(res.libraries.begin(), "wxwidgets");
		}
		for (const auto& libId : res.libraries) {
			auto it = cfg.deps.find(libId);
			if (it == cfg.deps.end()) continue;
			if (it->second.mode != ProvideMode::Binaries && it->second.mode != ProvideMode::Sources) continue;
			DoctorEntry d = VerifyLibrary(catalog, libId, it->second);
			est.totalBytes += d.totalBytes;
			est.totalFiles += d.fileCount;
			est.libraries.push_back(std::move(d));
		}
		// Estimate copy time assuming ~150 MB/s + 0.15 ms per file overhead.
		est.estimatedSeconds = (static_cast<double>(est.totalBytes) / (150.0 * 1024.0 * 1024.0))
			+ (static_cast<double>(est.totalFiles) * 0.00015);
		return est;
	}

	ScanBundleReport ScanDependenciesRoot(const Catalog& catalog, ProjectConfig& cfg, const std::string& bundleRoot) {
		ScanBundleReport rep;
		rep.root = bundleRoot;
		const fs::path rootPath(bundleRoot);
		for (const auto& [libId, lib] : catalog.libraries) {
			auto& ds = cfg.deps[libId];
			ds.sharedRoot = bundleRoot;
			const fs::path found = findSubfolderInBundle(lib, rootPath);
			if (!found.empty()) {
				ds.folder = found.filename().string();
				ds.sourcePath = found.string();
				rep.foundLibs.push_back(libId);
			}
			else {
				if (ds.folder.empty()) ds.folder = lib.folder;
				rep.missingLibs.push_back(libId);
			}
		}
		return rep;
	}

	std::string FindBundledDependenciesRoot(const std::string& creatorRoot, const std::string& exePath) {
		std::error_code ec;
		auto hasSubdirs = [&](const fs::path& p) {
			if (!fs::is_directory(p, ec)) return false;
			for (const auto& entry : fs::directory_iterator(p, fs::directory_options::skip_permission_denied, ec)) {
				if (ec) { ec.clear(); continue; }
				if (entry.is_directory(ec)) return true;
			}
			return false;
		};
		std::vector<fs::path> candidates;
		if (!exePath.empty()) {
			const fs::path exeDir = fs::path(exePath).parent_path();
			if (!exeDir.empty()) candidates.push_back(exeDir / "lib_dependencies");
		}
		if (!creatorRoot.empty()) {
			candidates.push_back(fs::path(creatorRoot) / "lib_dependencies");
		}
		const fs::path cwd = fs::current_path(ec);
		if (!cwd.empty()) candidates.push_back(cwd / "lib_dependencies");
		for (const auto& c : candidates) {
			if (hasSubdirs(c)) return fs::weakly_canonical(c, ec).empty() ? c.string() : fs::weakly_canonical(c, ec).string();
		}
		return "";
	}

}
