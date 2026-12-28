/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LGPL-3.0-or-later
 * This file is part of Template App - see COPYING and COPYING.LESSER.
 */

#pragma once

#include <string>

#include <wx/colour.h>
#include <wx/window.h>

/*!
 * \file Theme.h
 * \brief Light / dark / system appearance and accent colours (matching DB_Tools).
 *
 * The saved choice ("theme=dark|light|system" in AppSettings) is applied at startup, before the
 * first window, through wxApp::SetAppearance() (wxWidgets 3.3+) - the only moment wxWidgets
 * applies it completely. switchNow() changes it while running ("Use now"): the app's own colours
 * of every open window, and of every window shown afterwards (App::FilterEvent() calls
 * onWindowShown()). With wxWidgets 3.3.4+ the parts drawn by Windows itself (title bars, scroll
 * bars) switch too; with older versions they follow at the next start.
 */
namespace Theme {
	/*! \brief The theme saved in AppSettings: "light", "dark" or "system" (as OS). */
	std::string savedChoice();
	/*! \brief Saves the theme for the next start: "light", "dark" or "system". */
	void saveChoice(const std::string& choice);
	/*! \brief The theme saved in AppSettings is dark ("system": OS is dark now). */
	bool savedDark();
	/*! \brief Saves the theme for the next start (true = dark). */
	void save(bool dark);

	/*! \brief The accent colours (Settings > Theme): Blue, Green, Purple, Orange, Red. */
	inline constexpr int kAccents = 5;
	/*! \brief Accent i as a colour (0 ... kAccents - 1). */
	wxColour accentColour(int i);
	/*! \brief Accent name for index i (0 ... kAccents - 1). */
	const char* accentName(int i);
	/*! \brief The accent chosen ("accent" in AppSettings, defaulting to ThemeDefaults::kAccentHex). */
	int accentIndex();
	void setAccent(int i);
	/*! \brief The accent chosen, as a colour. */
	wxColour accent();
	/*! \brief The accent, faint on the current background. */
	wxColour accentTint();

	/*! \brief 8 background colour tones matching Reactor Control / UiKit: Plain (no tint), Slate, Green, Orange, Pink, Bordeaux, Teal, Lavender. */
	inline constexpr int kTones = 8;
	int toneIndex();
	void setTone(int i);
	const char* toneName(int tone);
	wxColour toneSwatch(int tone);
	wxColour surfaceBg(int tone, bool dark);
	wxColour paperBg(int tone, bool dark);
	wxColour inkFg(int tone, bool dark);

	/*! \brief Call once in OnInit() before creating any window. */
	void applyAtStartup();
	/*! \brief The theme the application started with (true = dark). */
	bool startupDark();
	/*! \brief The theme in use now: the live switch of this session, else the one it started with. */
	bool activeDark();
	/*! \brief A colour that reads on the current background: light for the dark theme, else dark. */
	wxColour readable(const wxColour& onLight, const wxColour& onDark);

	/*!
	 * \brief Live switch. Returns true if the whole appearance switched (native parts included),
	 * false if only the application's colours did (restart to apply it completely).
	 */
	bool switchNow(bool dark);
	/*! \brief Recolours win (and its children) for the active theme and tone. */
	void onWindowShown(wxWindow* win);
	/*! \brief Recolours win and its children for the given theme. */
	void applyColours(wxWindow* win, bool dark);
	/*! \brief Recolours win and its children for a specific tone and dark/light mode (used for live dialog preview). */
	void applyToneColours(wxWindow* win, int tone, bool dark);
}
