/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LGPL-3.0-or-later
 * This file is part of Template App - see COPYING and COPYING.LESSER.
 */

/*!
 * \file App.cpp
 * \brief Implementation of App.h.
 */

#include "App.h"
#include "AppInfo.h"
#include "AppSettings.h"
#include "BuildInfo.h"
#include "DataDir.h"
#include "I18n.h"
#include "Log.h"
#include "MainWindow.h"
#include "Theme.h"
#include "Trace.h"

#if defined(APP_WITH_WXGRAPH) && __has_include(<wxGraph/WxGraphExport.h>)
#include <wxGraph/WxGraphExport.h>
#define APP_HAS_WXGRAPH_LOG 1
#endif

#include <wx/iconbndl.h>
#include <wx/toplevel.h>

#if __has_include("CadPhysicsMediaShowcasePanel.h")
#define CADMEDIA_NO_MINIAUDIO_IMPL 1
#include "CadPhysicsMediaShowcasePanel.h"
#define APP_HAS_CADMEDIA_MIRROR 1
#endif

wxIMPLEMENT_APP(App);

bool App::OnInit() {
#ifdef APP_HAS_CADMEDIA_MIRROR
	if (ModuleShowcase::CadPhysicsMediaUI::maybeRunGlMirrorFromArgs(argc, argv)) {
		return false;
	}
#endif
	if (!wxApp::OnInit()) return false;
	SetAppDisplayName(wxString::FromUTF8(AppInfo::kName));

	// Log first, so everything after it is recorded (<data folder>/log.txt).
	const auto initLevel = static_cast<LogLevel>(AppSettings::getInt("logLevel", static_cast<int>(LogLevel::Info)));
	Log::setLevel(initLevel);
	Log::enableFile(DataDir::file("log.txt"));

#ifdef APP_HAS_WXGRAPH_LOG
	WxGraph::setLogCallback(
		[](int lvl, const char* msg) {
			if (msg) Log::write(static_cast<LogLevel>(lvl), msg);
		},
		[](int lvl) -> bool {
			return Log::isEnabled(static_cast<LogLevel>(lvl));
		});
#endif

	MGP_TRACE();
	Log::info(std::string(AppInfo::kName) + " " + GetCompactVersion() + " starting, data folder: " + DataDir::path().string());

	const std::string lang = AppSettings::getString("language", "en");
	Log::verbose("App::OnInit(): logLevel=" + std::string(Log::levelName(initLevel))
		+ ", language=" + lang + ", theme=" + Theme::savedChoice()
		+ ", tone=" + std::string(Theme::toneName(Theme::toneIndex())));

	I18n::load(lang);
	Theme::applyAtStartup(); // before the first window

	auto* frame = new MainWindow();
	frame->Show(true);
	return true;
}

int App::OnExit() {
	MGP_TRACE();
	Log::info("Exiting.");
#ifdef APP_HAS_WXGRAPH_LOG
	WxGraph::setLogCallback(nullptr, nullptr);
#endif
	Log::enableFile({});
	return wxApp::OnExit();
}

int App::FilterEvent(wxEvent& event) {
	if (event.GetEventType() == wxEVT_SHOW && static_cast<wxShowEvent&>(event).IsShown()) {
		if (auto* tlw = wxDynamicCast(event.GetEventObject(), wxTopLevelWindow)) {
#ifdef __WXMSW__
			// The application icon (art\app.ico, "appicon" in the .rc) on every window and dialog.
			static const wxIconBundle icons("appicon", nullptr);
			if (tlw->GetIcons().IsEmpty() && icons.IsOk()) tlw->SetIcons(icons);
#endif
			Theme::onWindowShown(tlw);
		}
	}
	return wxApp::FilterEvent(event);
}
