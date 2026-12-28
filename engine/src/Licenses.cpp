/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#include "Licenses.h"

#include <algorithm>
#include <cctype>

namespace Engine {

	namespace {

		std::string toLower(std::string s) {
			for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			return s;
		}

		bool contains(const std::string& hay, const std::string& needle) {
			return hay.find(needle) != std::string::npos;
		}

	} // namespace

	const std::vector<LicenseOption>& AppLicenseOptions() {
		static const std::vector<LicenseOption> options = {
			{ "LicenseRef-Proprietary", "Proprietary (All rights reserved)", LicenseKind::Proprietary },
			{ "LGPL-3.0-or-later",      "GNU LGPL v3.0 or later",          LicenseKind::WeakCopyleft },
			{ "GPL-3.0-or-later",       "GNU GPL v3.0 or later",           LicenseKind::StrongCopyleft },
			{ "MIT",                    "MIT License",                     LicenseKind::Permissive },
			{ "BSD-3-Clause",           "BSD 3-Clause License",            LicenseKind::Permissive },
			{ "Apache-2.0",             "Apache License 2.0",              LicenseKind::Permissive },
		};
		return options;
	}

	LicenseKind Classify(const std::string& spdx) {
		const std::string s = toLower(spdx);
		if (s.empty()) return LicenseKind::Unknown;
		if (contains(s, "proprietary")) return LicenseKind::Proprietary;

		if (contains(s, "wxwindows-exception") || contains(s, "wxwidgets"))
			return LicenseKind::WeakCopyleft;
		if (contains(s, "lgpl") || contains(s, "mpl"))
			return LicenseKind::WeakCopyleft;
		if (contains(s, "agpl") || contains(s, "gpl"))
			return LicenseKind::StrongCopyleft;

		if (contains(s, "mit") || contains(s, "bsd") || contains(s, "bsl") || contains(s, "zlib") ||
			contains(s, "isc") || contains(s, "apache") || contains(s, "unlicense") ||
			contains(s, "public-domain") || contains(s, "cc0") || contains(s, "openssl") ||
			contains(s, "freetype") || contains(s, "ftl") || contains(s, "libpng") ||
			contains(s, "curl") || contains(s, "ijg"))
			return LicenseKind::Permissive;

		return LicenseKind::Unknown;
	}

	std::vector<LicenseIssue> CheckLicense(const std::string& appSpdx, const std::string& libraryId,
		const std::string& librarySpdx, bool staticLink) {
		std::vector<LicenseIssue> out;
		const LicenseKind app = Classify(appSpdx);
		const LicenseKind lib = Classify(librarySpdx);

		if (lib == LicenseKind::Unknown) {
			out.push_back({ LicenseIssue::Level::Warning, libraryId,
				"library licence '" + librarySpdx + "' is unrecognised; verify compatibility manually" });
			return out;
		}

		if (lib == LicenseKind::StrongCopyleft && app != LicenseKind::StrongCopyleft) {
			out.push_back({ LicenseIssue::Level::Error, libraryId,
				"library is " + librarySpdx + " (strong copyleft), which is incompatible with '" + appSpdx + "'" });
			return out;
		}

		if (lib == LicenseKind::WeakCopyleft && app == LicenseKind::Proprietary && staticLink) {
			const std::string s = toLower(librarySpdx);
			if (!contains(s, "wxwindows-exception")) {
				out.push_back({ LicenseIssue::Level::Warning, libraryId,
					"library is " + librarySpdx + "; static linking in a proprietary app cannot be commercialized unless relinkable object files are provided (use dynamic DLL linking)" });
			}
		}

		if (app == LicenseKind::Permissive && lib == LicenseKind::WeakCopyleft) {
			out.push_back({ LicenseIssue::Level::Note, libraryId,
				"library is " + librarySpdx + "; keep its notices and source availability obligations" });
		}

		return out;
	}

}
