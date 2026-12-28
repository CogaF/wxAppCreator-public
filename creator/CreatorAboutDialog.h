/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#pragma once

#include "Catalog.h"

#include <wx/dialog.h>
#include <string>

/*!
 * \file CreatorAboutDialog.h
 * \brief Help > About: 5-tab About window (About, Developer, Dependencies, Changes, System)
 * matching the wxAppTemplate style.
 */
class CreatorAboutDialog : public wxDialog {
public:
	CreatorAboutDialog(wxWindow* parent, const std::string& creatorRoot, const Engine::Catalog& catalog);
};
