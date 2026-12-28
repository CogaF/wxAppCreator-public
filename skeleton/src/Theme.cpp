/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LGPL-3.0-or-later
 * This file is part of Template App - see COPYING and COPYING.LESSER.
 */

/*!
 * \file Theme.cpp
 * \brief Implementation of Theme.h.
 */

#include "Theme.h"
#include "AppSettings.h"
#include "Log.h"
#include "Trace.h"

#include <algorithm>
#include <cctype>
#include <cmath>

#include <wx/app.h>
#include <wx/settings.h>
#include <wx/choice.h>
#include <wx/combobox.h>
#include <wx/listbox.h>
#include <wx/listctrl.h>
#include <wx/notebook.h>
#include <wx/textctrl.h>
#include <wx/toplevel.h>

#if __has_include("ThemeDefaults.h")
#include "ThemeDefaults.h"
#define APP_HAS_THEME_DEFAULTS 1
#endif

namespace {
	bool g_startupDark = false;
	int g_liveOverride = -1; // -1 none, 0 dark, 1 light (see switchNow())

	const wxColour kDarkBackground(30, 30, 30);
	const wxColour kDarkForeground(220, 220, 220);

	wxColour hsl(double h, double s, double l) {
		auto f = [h, s, l](double n) {
			const double k = std::fmod(n + h / 30.0, 12.0);
			const double a = s * (std::min)(l, 1.0 - l);
			return static_cast<unsigned char>(std::lround(255.0 * (l - a * (std::max)(-1.0, (std::min)({ k - 3.0, 9.0 - k, 1.0 })))));
		};
		return wxColour(f(0), f(8), f(4));
	}

	struct ToneSpec {
		const char* name;
		double hue;
		double lightTint;
		double darkTint;
		double accentHue;
		double accentSat;
		double lightAccentL;
		double darkAccentL;
	};

	const ToneSpec kToneSpecs[8] = {
		{ "Plain",    0.0,   0.0,  0.0,  215.0, 0.75, 0.45, 0.65 }, // 0: no colour tint
		{ "Slate",    212.0, 0.16, 0.24, 215.0, 0.64, 0.40, 0.74 }, // 1: Cloud / Midnight
		{ "Green",    148.0, 0.30, 0.28, 148.0, 0.55, 0.30, 0.62 }, // 2: Mint / Forest
		{ "Orange",   26.0,  0.70, 0.30, 28.0,  0.88, 0.42, 0.64 }, // 3: Apricot / Ember
		{ "Pink",     332.0, 0.55, 0.26, 330.0, 0.68, 0.45, 0.74 }, // 4: Blossom / Mulberry
		{ "Bordeaux", 348.0, 0.35, 0.30, 348.0, 0.58, 0.32, 0.68 }, // 5: Rosewood / Merlot
		{ "Teal",     188.0, 0.38, 0.32, 185.0, 0.68, 0.30, 0.58 }, // 6: Lagoon / Abyss
		{ "Lavender", 266.0, 0.42, 0.24, 264.0, 0.60, 0.48, 0.76 }, // 7: Lavender / Plum
	};

	std::string defaultThemeName() {
#ifdef APP_HAS_THEME_DEFAULTS
		std::string t = ThemeDefaults::kTheme;
		for (char& c : t) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		if (t == "dark" || t == "system" || t == "light") return t;
#endif
		return "light";
	}

	int defaultAccentIdx() {
#ifdef APP_HAS_THEME_DEFAULTS
		std::string hex = ThemeDefaults::kAccentHex;
		for (char& c : hex) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		if (hex == "#16a34a") return 1;
		if (hex == "#7c3aed") return 2;
		if (hex == "#ea7a12") return 3;
		if (hex == "#dc2626") return 4;
#endif
		return 0;
	}
}

namespace Theme {

std::string savedChoice() {
	const std::string t = AppSettings::getString("theme", defaultThemeName());
	return t == "dark" || t == "system" ? t : "light";
}
void saveChoice(const std::string& choice) {
	AppSettings::set("theme", choice == "dark" || choice == "system" ? choice : "light");
}
bool savedDark() {
	const std::string t = savedChoice();
#if wxCHECK_VERSION(3, 3, 0)
	if (t == "system") return wxSystemSettings::GetAppearance().IsSystemDark();
#endif
	return t == "dark";
}
void save(bool dark) { AppSettings::set("theme", dark ? "dark" : "light"); }

wxColour accentColour(int i) {
	static const wxColour c[kAccents] = {
		wxColour(31, 111, 209),  // Blue
		wxColour(22, 163, 74),   // Green
		wxColour(124, 58, 237),  // Purple
		wxColour(234, 122, 18),  // Orange
		wxColour(220, 38, 38)    // Red
	};
	return c[std::clamp(i, 0, kAccents - 1)];
}
const char* accentName(int i) {
	static const char* names[kAccents] = { "Blue", "Green", "Purple", "Orange", "Red" };
	return names[std::clamp(i, 0, kAccents - 1)];
}
int accentIndex() { return std::clamp(AppSettings::getInt("accent", defaultAccentIdx()), 0, kAccents - 1); }
void setAccent(int i) { AppSettings::setInt("accent", std::clamp(i, 0, kAccents - 1)); }

int toneIndex() { return std::clamp(AppSettings::getInt("themeTone", 0), 0, kTones - 1); }
void setTone(int i) { AppSettings::setInt("themeTone", std::clamp(i, 0, kTones - 1)); }
const char* toneName(int tone) { return kToneSpecs[std::clamp(tone, 0, kTones - 1)].name; }
wxColour toneSwatch(int tone) {
	const int idx = std::clamp(tone, 0, kTones - 1);
	if (idx == 0) return wxColour(138, 138, 138);
	const auto& s = kToneSpecs[idx];
	return hsl(s.accentHue, s.accentSat, activeDark() ? s.darkAccentL : s.lightAccentL);
}
wxColour surfaceBg(int tone, bool dark) {
	const int idx = std::clamp(tone, 0, kTones - 1);
	if (idx == 0) return dark ? kDarkBackground : wxColour(240, 240, 240);
	const auto& s = kToneSpecs[idx];
	if (idx == 1) return dark ? wxColour(0x11, 0x16, 0x1c) : wxColour(0xf3, 0xf5, 0xf7);
	return dark ? hsl(s.hue, s.darkTint, 0.075) : hsl(s.hue, s.lightTint, 0.965);
}
wxColour paperBg(int tone, bool dark) {
	const int idx = std::clamp(tone, 0, kTones - 1);
	if (idx == 0) return dark ? kDarkBackground : *wxWHITE;
	const auto& s = kToneSpecs[idx];
	if (idx == 1) return dark ? wxColour(0x18, 0x20, 0x29) : *wxWHITE;
	return dark ? hsl(s.hue, s.darkTint, 0.105) : *wxWHITE;
}
wxColour inkFg(int tone, bool dark) {
	const int idx = std::clamp(tone, 0, kTones - 1);
	if (idx == 0) return dark ? kDarkForeground : *wxBLACK;
	const auto& s = kToneSpecs[idx];
	if (idx == 1) return dark ? wxColour(0xe4, 0xe9, 0xee) : wxColour(0x17, 0x20, 0x2a);
	return dark ? hsl(s.hue, 0.18, 0.91) : hsl(s.hue, 0.30, 0.13);
}

wxColour accent() {
	const int t = toneIndex();
	if (t > 0) return toneSwatch(t);
	return accentColour(accentIndex());
}
wxColour accentTint() {
	const wxColour a = accent();
	const wxColour bg = surfaceBg(toneIndex(), activeDark());
	auto mix = [](unsigned char x, unsigned char y) { return static_cast<unsigned char>((x * 2 + y * 8) / 10); };
	return wxColour(mix(a.Red(), bg.Red()), mix(a.Green(), bg.Green()), mix(a.Blue(), bg.Blue()));
}
bool startupDark() { return g_startupDark; }
bool activeDark() { return g_liveOverride >= 0 ? g_liveOverride == 0 : g_startupDark; }
wxColour readable(const wxColour& onLight, const wxColour& onDark) { return activeDark() ? onDark : onLight; }

void applyAtStartup() {
	MGP_TRACE();
	g_startupDark = savedDark();
	Log::verbose("Theme::applyAtStartup(): choice=" + savedChoice()
		+ ", dark=" + std::string(g_startupDark ? "true" : "false")
		+ ", tone=" + std::string(toneName(toneIndex())));
#if wxCHECK_VERSION(3, 3, 0)
	const auto result = wxTheApp->SetAppearance(g_startupDark ? wxApp::Appearance::Dark : wxApp::Appearance::Light);
	if (result != wxApp::AppearanceResult::Ok) Log::warning("Theme: the system appearance could not be set.");
#endif
}

void applyToneColours(wxWindow* win, int tone, bool dark) {
	if (!win) return;
	if (tone == 0 && !dark && !g_startupDark && g_liveOverride < 0) {
		win->SetBackgroundColour(wxNullColour);
		win->SetForegroundColour(wxNullColour);
	}
	else if (tone == 0 && !dark && !g_startupDark) {
		win->SetBackgroundColour(wxNullColour);
		win->SetForegroundColour(wxNullColour);
	}
	else {
		const bool isInput = wxDynamicCast(win, wxTextCtrl) || wxDynamicCast(win, wxListBox) ||
			wxDynamicCast(win, wxChoice) || wxDynamicCast(win, wxComboBox) || wxDynamicCast(win, wxListCtrl);
		win->SetBackgroundColour(isInput ? paperBg(tone, dark) : surfaceBg(tone, dark));
		win->SetForegroundColour(inkFg(tone, dark));
	}
	for (wxWindow* child : win->GetChildren()) applyToneColours(child, tone, dark);
	win->Refresh();
}

void applyColours(wxWindow* win, bool dark) {
	applyToneColours(win, toneIndex(), dark);
}

bool switchNow(bool dark) {
	MGP_TRACE_ARGS(dark);
	bool nativeSwitched = false;
#if wxCHECK_VERSION(3, 3, 4)
	// Up to 3.3.3 SetAppearance() refuses once a window exists (CannotChange); 3.3.4 switches live.
	nativeSwitched = wxTheApp->SetAppearance(dark ? wxApp::Appearance::Dark : wxApp::Appearance::Light)
		== wxApp::AppearanceResult::Ok;
#endif
	g_liveOverride = dark ? 0 : 1;
	for (wxWindow* tlw : wxTopLevelWindows) applyColours(tlw, dark);
	Log::verbose("Theme::switchNow(): dark=" + std::string(dark ? "true" : "false")
		+ ", tone=" + std::string(toneName(toneIndex()))
		+ ", nativeSwitched=" + std::string(nativeSwitched ? "true" : "false"));
	return nativeSwitched;
}

void onWindowShown(wxWindow* win) {
	if (g_liveOverride >= 0 || toneIndex() > 0 || activeDark()) applyColours(win, activeDark());
}

} // namespace Theme
