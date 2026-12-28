/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 */

#include "PdfOut.h"
#include <podofo/podofo.h>

namespace PdfOut {
	bool WriteSimplePdf(const std::string& filePath, const std::string& title,
		const std::vector<std::string>& lines, std::string& error) {
		try {
			PoDoFo::PdfMemDocument doc;
			auto& page = doc.GetPages().CreatePage(PoDoFo::PdfPage::CreateStandardPageSize(PoDoFo::PdfPageSize::A4));
			PoDoFo::PdfPainter painter;
			painter.SetCanvas(page);
			auto* font = doc.GetFonts().SearchFont("Arial");
			if (font) {
				painter.TextState.SetFont(*font, 14.0);
				painter.DrawText(title, 50.0, 780.0);
				painter.TextState.SetFont(*font, 10.0);
				double y = 755.0;
				for (const auto& line : lines) {
					if (y < 50.0) break;
					painter.DrawText(line, 50.0, y);
					y -= 14.0;
				}
			}
			painter.FinishDrawing();
			doc.Save(filePath);
			return true;
		}
		catch (const std::exception& ex) {
			error = ex.what();
			return false;
		}
	}
}
