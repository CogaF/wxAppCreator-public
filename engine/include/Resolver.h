/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#pragma once

#include "Catalog.h"
#include "Licenses.h"

#include <set>
#include <string>
#include <vector>

/*!
 * \file Resolver.h
 * \brief Turns the user's ticks into a consistent selection: adds what the ticked modules need, finds
 * conflicts and unknown names, orders modules and libraries so that every entry comes after what it
 * needs, and checks the libraries' licences against the application's.
 */
namespace Engine {

	/*! \brief What the resolver needs. */
	struct ResolveRequest {
		std::vector<std::string> modules; /*!< the ticked module ids (required modules are added anyway) */
		std::string appLicense = "LicenseRef-Proprietary";
		bool staticLink = true;           /*!< static builds chosen (licence notes for LGPL) */
	};

	/*! \brief The outcome. ok() is false when errors is not empty. */
	struct Resolution {
		std::vector<std::string> modules;    /*!< every module, needed ones first */
		std::vector<std::string> libraries;  /*!< every library, needed ones first */
		std::vector<std::string> added;      /*!< modules added because something needs them */
		std::vector<std::string> errors;     /*!< unknown ids, conflicts, cycles */
		std::vector<LicenseIssue> licenses;  /*!< licence findings */
		std::set<std::string> defines;       /*!< all preprocessor symbols */
		std::set<std::string> systemLibs;    /*!< all Windows libraries */

		bool ok() const { return errors.empty(); }
		/*! \brief true if a licence finding is an error. */
		bool licenseBlocked() const;
	};

	/*! \brief Resolves req against catalog. */
	Resolution Resolve(const Catalog& catalog, const ResolveRequest& req);

	/*! \brief The module ids ticked by default (the wizard's starting point). */
	std::vector<std::string> DefaultSelection(const Catalog& catalog);

}
