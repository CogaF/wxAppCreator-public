/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#pragma once

#include <string>
#include <vector>

/*!
 * \file Licenses.h
 * \brief The licences a generated application can have and the check of the chosen libraries against
 * them. Advice for the wizard, not legal advice.
 */
namespace Engine {

	/*! \brief How strongly a licence binds the code that uses it. */
	enum class LicenseKind {
		Proprietary, /*!< all rights reserved */
		Permissive,  /*!< MIT, BSD, Zlib, ISC, Apache-2.0, public domain, wxWindows */
		WeakCopyleft,/*!< LGPL, MPL: the library's own changes stay open; linking is allowed */
		StrongCopyleft, /*!< GPL, AGPL: the whole application takes the licence */
		Unknown
	};

	/*! \brief A licence the wizard offers for the application. */
	struct LicenseOption {
		std::string spdx;  /*!< "MIT", "LGPL-3.0-or-later", "LicenseRef-Proprietary" */
		std::string name;  /*!< "MIT License" */
		LicenseKind kind;
	};

	/*! \brief The offered application licences (first = proprietary, all rights reserved). */
	const std::vector<LicenseOption>& AppLicenseOptions();

	/*! \brief Classifies an SPDX expression; "WITH ...-exception" makes LGPL/GPL weak (wxWindows). */
	LicenseKind Classify(const std::string& spdx);

	/*! \brief One finding of the check. */
	struct LicenseIssue {
		enum class Level { Note, Warning, Error } level;
		std::string library;  /*!< library id */
		std::string message;
	};

	/*! \brief Checks a library licence against the application's. staticLink: linked into the exe. */
	std::vector<LicenseIssue> CheckLicense(const std::string& appSpdx, const std::string& libraryId,
		const std::string& librarySpdx, bool staticLink);

}
