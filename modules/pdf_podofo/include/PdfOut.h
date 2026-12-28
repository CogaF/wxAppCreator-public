/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 */

#pragma once

#include <string>
#include <vector>

namespace PdfOut {
	/*! \brief Writes a multi-line UTF-8 text report to a PDF file using PoDoFo. */
	bool WriteSimplePdf(const std::string& filePath, const std::string& title,
		const std::vector<std::string>& lines, std::string& error);
}
