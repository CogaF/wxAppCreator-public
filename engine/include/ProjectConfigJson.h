/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#pragma once

#include "Generator.h"

#include <string>

/*!
 * \file ProjectConfigJson.h
 * \brief Reads and writes ProjectConfig as JSON (used for presets and --config).
 */
namespace Engine {

	/*! \brief Parses JSON text into cfg (fields absent in JSON keep their current values). */
	bool ParseProjectConfig(const std::string& json, ProjectConfig& cfg, std::string& reason);

	/*! \brief Loads JSON from path into cfg. */
	bool LoadProjectConfigFile(const std::string& path, ProjectConfig& cfg, std::string& reason);

	/*! \brief Serialises cfg to formatted JSON. */
	std::string SerializeProjectConfig(const ProjectConfig& cfg);

	/*! \brief Writes cfg as JSON to path. */
	bool SaveProjectConfigFile(const std::string& path, const ProjectConfig& cfg, std::string& reason);

}
