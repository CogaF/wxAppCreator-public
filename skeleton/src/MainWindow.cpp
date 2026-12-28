/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LGPL-3.0-or-later
 * This file is part of Template App - see COPYING and COPYING.LESSER.
 */

/*!
 * \file MainWindow.cpp
 * \brief Implementation of MainWindow.h.
 */

#include "MainWindow.h"
#include "AboutDialog.h"
#include "AppInfo.h"
#include "AppSettings.h"
#include "AutomationDialog.h"
#include "BuildInfo.h"
#include "DataDir.h"
#include "DataEntry.h"
#include "GuiUtils.h"
#include "HexUtils.h"
#include "I18n.h"
#include "Log.h"
#include "LogViewerFrame.h"
#include "SerialConfigDialog.h"
#include "StatusLed.h"
#include "Theme.h"
#include "TimeUtils.h"
#include "Trace.h"
#include "UVT.h"
#include "Version.h"

#include <optional>
#include <sstream>

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/choicdlg.h>
#include <wx/dcbuffer.h>
#include <wx/filedlg.h>
#include <wx/graphics.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/notebook.h>
#include <wx/panel.h>
#include <wx/radiobut.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/statusbr.h>
#include <wx/stdpaths.h>

#if __has_include("ModuleShowcaseTabs.h")
#include "ModuleShowcaseTabs.h"
#define APP_HAS_SHOWCASE_TABS 1
#endif
#include <wx/textctrl.h>
#include <wx/utils.h>

namespace {
	enum MenuId {
		ID_SERIAL_SETTINGS = wxID_HIGHEST + 1,
		ID_AUTO_REPLIES,
		ID_PERIODIC,
		ID_CLEAR_CONSOLE,
		ID_THEME,
		ID_LANGUAGE,
		ID_SHOW_LOGS,
		ID_OPEN_DATA_FOLDER,
		ID_VERSION_INFO,
	};

	// Console colours, readable on light and dark backgrounds.
	const wxColour kTimeColour(128, 128, 128);
	const wxColour kRxColour(0, 120, 215);
	const wxColour kTxColour(210, 100, 0);
	const wxColour kAutoReplyColour(160, 70, 210);
	const wxColour kPeriodicColour(0, 150, 80);
	const wxColour kErrorColour(220, 40, 40);

	/*! \brief A wxTimer that calls a function. */
	class FunctionTimer : public wxTimer {
	public:
		explicit FunctionTimer(std::function<void()> fn) : fn_(std::move(fn)) {}
		void Notify() override { fn_(); }
	private:
		std::function<void()> fn_;
	};
}

MainWindow::MainWindow()
	: wxFrame(nullptr, wxID_ANY, wxString::FromUTF8(GetWindowTitle()), wxDefaultPosition, wxSize(900, 600)),
	  logTimer_(this) {
	MGP_TRACE();
	if (const auto saved = SerialConfig::fromString(AppSettings::getString("serialPort"))) config_ = *saved;
	loadAutomation();

	buildMenus();
	buildContent();
	logViewer_ = new LogViewerFrame(this, wxString::FromUTF8(GetWindowTitle()) + " - Log");
	CreateStatusBar(2);
	SetStatusText(tr(UVT::STATUSBAR_READY), 0);
	updatePortControls();
	Layout();
	SendSizeEvent();

	if (db_.open(DataDir::file("events.db"))) {
		db_.exec("CREATE TABLE IF NOT EXISTS events("
			"id INTEGER PRIMARY KEY, time_utc TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP, kind TEXT NOT NULL, text TEXT)");
		recordEvent("app", "started " + GetCompactVersion());
	}

	monitor_ = std::make_unique<SerialMonitor>(link_, this, [this](std::vector<SerialMonitor::Event>& events) { onSerialEvents(events); });
	Bind(wxEVT_TIMER, &MainWindow::onLogTimer, this, logTimer_.GetId());
	Bind(wxEVT_CLOSE_WINDOW, &MainWindow::onClose, this);
	logTimer_.Start(200);

	if (Theme::startupDark() || Theme::toneIndex() > 0) Theme::applyColours(this, Theme::activeDark());
	Centre();
	Log::verbose("MainWindow: ready (serial=" + (config_.isValid() ? config_.describe() : std::string("unset"))
		+ ", autoReplies=" + std::to_string(autoReplies_.size())
		+ ", periodic=" + std::to_string(periodic_.size()) + ")");
}

MainWindow::~MainWindow() {
	stopPeriodic();
	if (monitor_) monitor_->stop();
	link_.close();
}

void MainWindow::buildMenus() {
	auto* file = new wxMenu();
	file->Append(wxID_EXIT, tr(UVT::MENU_EXIT));

	auto* serialMenu = new wxMenu();
	serialMenu->Append(ID_SERIAL_SETTINGS, tr(UVT::MENU_SERIAL_PORT));
	serialMenu->AppendSeparator();
	serialMenu->Append(ID_AUTO_REPLIES, tr(UVT::MENU_AUTO_REPLIES));
	serialMenu->Append(ID_PERIODIC, tr(UVT::MENU_PERIODIC));
	serialMenu->AppendSeparator();
	serialMenu->Append(ID_CLEAR_CONSOLE, tr(UVT::MENU_CLEAR_CONSOLE));

	auto* settings = new wxMenu();
	settings->Append(ID_THEME, tr(UVT::MENU_THEME));
	settings->Append(ID_LANGUAGE, tr(UVT::MENU_LANGUAGE));
	settings->Append(ID_SHOW_LOGS, "&Show Logs\tCtrl-L");
	settings->AppendSeparator();
	settings->Append(ID_OPEN_DATA_FOLDER, tr(UVT::MENU_OPEN_DATA_FOLDER));

	auto* help = new wxMenu();
	help->Append(ID_VERSION_INFO, tr(UVT::MENU_VERSION_INFO));
	help->Append(wxID_ABOUT, tr(UVT::MENU_ABOUT));

	auto* bar = new wxMenuBar();
	bar->Append(file, tr(UVT::MENU_FILE));
	bar->Append(serialMenu, tr(UVT::MENU_SERIAL));
	bar->Append(settings, tr(UVT::MENU_SETTINGS));
	bar->Append(help, tr(UVT::MENU_HELP));
	SetMenuBar(bar);

	Bind(wxEVT_MENU, [this](wxCommandEvent&) { Close(); }, wxID_EXIT);
	Bind(wxEVT_MENU, &MainWindow::onSerialSettings, this, ID_SERIAL_SETTINGS);
	Bind(wxEVT_MENU, [this](wxCommandEvent&) { onEditAutomation(false); }, ID_AUTO_REPLIES);
	Bind(wxEVT_MENU, [this](wxCommandEvent&) { onEditAutomation(true); }, ID_PERIODIC);
	Bind(wxEVT_MENU, [this](wxCommandEvent&) { console_->Clear(); }, ID_CLEAR_CONSOLE);
	Bind(wxEVT_MENU, &MainWindow::onTheme, this, ID_THEME);
	Bind(wxEVT_MENU, &MainWindow::onLanguage, this, ID_LANGUAGE);
	Bind(wxEVT_MENU, &MainWindow::onShowLogs, this, ID_SHOW_LOGS);
	Bind(wxEVT_MENU, &MainWindow::onOpenDataFolder, this, ID_OPEN_DATA_FOLDER);
	Bind(wxEVT_MENU, &MainWindow::onVersionInfo, this, ID_VERSION_INFO);
	Bind(wxEVT_MENU, &MainWindow::onAbout, this, wxID_ABOUT);
}

void MainWindow::buildContent() {
#ifdef APP_HAS_SHOWCASE_TABS
	auto* rootPanel = new wxPanel(this);
	auto* book = new wxNotebook(rootPanel, wxID_ANY);
	auto* panel = new wxPanel(book);
#else
	auto* panel = new wxPanel(this);
#endif
	auto* top = new wxBoxSizer(wxVERTICAL);

	// Port: LED, settings, open / close.
	auto* portRow = new wxBoxSizer(wxHORIZONTAL);
	portLed_ = new StatusLed(panel);
	portRow->Add(portLed_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
	portRow->Add(new wxStaticText(panel, wxID_ANY, tr(UVT::PORT_LABEL)), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
	portText_ = new wxStaticText(panel, wxID_ANY, wxEmptyString);
	portRow->Add(portText_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
	portButton_ = new wxButton(panel, wxID_ANY, tr(UVT::OPEN_PORT_BTN));
	portButton_->Bind(wxEVT_BUTTON, &MainWindow::onTogglePort, this);
	portRow->Add(portButton_, 0);
	top->Add(portRow, 0, wxEXPAND | wxALL, 8);

	// Send: notation, text, character table, Send.
	auto* sendBox = new wxStaticBoxSizer(wxHORIZONTAL, panel, tr(UVT::SEND_GROUP_LABEL));
	const auto savedFormat = SerialData::formatFromKey(AppSettings::getString("send.format", "hex"));
	sendEntry_ = new DataEntry(sendBox->GetStaticBox(), savedFormat ? *savedFormat : SerialData::DataFormat::Hex,
		wxString::FromUTF8(AppSettings::getString("send.text")), true);
	sendEntry_->SetOnEnter([this] { wxCommandEvent e; onSend(e); });
	sendBox->Add(sendEntry_, 1, wxEXPAND | wxALL, 4);
	sendButton_ = new wxButton(sendBox->GetStaticBox(), wxID_ANY, tr(UVT::SEND_BTN));
	sendButton_->Bind(wxEVT_BUTTON, &MainWindow::onSend, this);
	sendBox->Add(sendButton_, 0, wxALIGN_BOTTOM | wxALL, 4);
	top->Add(sendBox, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);

	// Automation: a switch, a summary and Edit... for each list.
	auto* autoRow = new wxBoxSizer(wxHORIZONTAL);
	auto automation = [&](const wxString& label, const char* key, wxCheckBox*& check, wxStaticText*& info, bool periodicPage) {
		check = new wxCheckBox(panel, wxID_ANY, label);
		check->SetValue(AppSettings::getBool(key, true));
		check->Bind(wxEVT_CHECKBOX, [this, key](wxCommandEvent& e) {
			AppSettings::setBool(key, e.IsChecked());
			applyAutomation();
		});
		info = new wxStaticText(panel, wxID_ANY, wxEmptyString);
		auto* edit = new wxButton(panel, wxID_ANY, tr(UVT::EDIT_BTN), wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT);
		edit->Bind(wxEVT_BUTTON, [this, periodicPage](wxCommandEvent&) { onEditAutomation(periodicPage); });
		autoRow->Add(check, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
		autoRow->Add(info, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
		autoRow->Add(edit, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 24);
	};
	automation(tr(UVT::AUTO_REPLIES_SWITCH), "automation.autoReplies", autoRepliesOn_, autoRepliesInfo_, false);
	automation(tr(UVT::PERIODIC_SWITCH), "automation.periodic", periodicOn_, periodicInfo_, true);
	top->Add(autoRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);

	// Serial console (logs open in the separate Show Logs window, Ctrl+L).
	const wxFont mono(9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);

	auto* consolePanel = new wxPanel(panel);
	auto* consoleSizer = new wxBoxSizer(wxVERTICAL);
	auto* consoleBar = new wxBoxSizer(wxHORIZONTAL);
	consoleBar->Add(new wxStaticText(consolePanel, wxID_ANY, tr(UVT::CONSOLE_LABEL)), 0, wxALIGN_CENTER_VERTICAL);
	consoleBar->AddStretchSpacer();
	auto option = [&](const wxString& label, const char* key, bool fallback) {
		auto* c = new wxCheckBox(consolePanel, wxID_ANY, label);
		c->SetValue(AppSettings::getBool(key, fallback));
		c->Bind(wxEVT_CHECKBOX, [key](wxCommandEvent& e) { AppSettings::setBool(key, e.IsChecked()); });
		consoleBar->Add(c, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
		return c;
	};
	consoleTime_ = option(tr(UVT::CONSOLE_TIMESTAMPS), "console.time", true);
	consoleHex_ = option(tr(UVT::CONSOLE_SHOW_HEX), "console.hex", true);
	consoleFollow_ = option(tr(UVT::CONSOLE_FOLLOW), "console.follow", true);
	auto* showLogsBtn = new wxButton(consolePanel, wxID_ANY, "Show Logs", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT);
	showLogsBtn->Bind(wxEVT_BUTTON, &MainWindow::onShowLogs, this);
	consoleBar->Add(showLogsBtn, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
	auto* clearConsole = new wxButton(consolePanel, wxID_ANY, tr(UVT::CLEAR_BTN), wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT);
	clearConsole->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { console_->Clear(); });
	consoleBar->Add(clearConsole, 0, wxALIGN_CENTER_VERTICAL);
	consoleSizer->Add(consoleBar, 0, wxEXPAND | wxBOTTOM, 2);
	console_ = new wxTextCtrl(consolePanel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
		wxTE_MULTILINE | wxTE_READONLY | wxTE_DONTWRAP | wxTE_RICH2);
	console_->SetFont(mono);
	consoleSizer->Add(console_, 1, wxEXPAND);
	consolePanel->SetSizer(consoleSizer);
	top->Add(consolePanel, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);

	panel->SetSizer(top);
#ifdef APP_HAS_SHOWCASE_TABS
	book->AddPage(panel, "Serial Monitor", true);
	ModuleShowcase::PopulateTabs(book);
	auto* rootSizer = new wxBoxSizer(wxVERTICAL);
	rootSizer->Add(book, 1, wxEXPAND);
	rootPanel->SetSizer(rootSizer);
	auto* frameSizer = new wxBoxSizer(wxVERTICAL);
	frameSizer->Add(rootPanel, 1, wxEXPAND);
	SetSizer(frameSizer);
#endif
	updateAutomationSummary();
}

// ------------------------------------------------------------------------------------------------
// Serial port
// ------------------------------------------------------------------------------------------------

void MainWindow::updatePortControls() {
	const bool open = link_.isOpen();
	portLed_->SetState(open ? StatusLed::State::Green : StatusLed::State::Off);
	portLed_->SetHint(open ? wxString::Format(tr(UVT::STATUSBAR_PORT_OPEN_FMT), wxString::FromUTF8(config_.describe())) : tr(UVT::STATUSBAR_PORT_CLOSED));
	portText_->SetLabel(config_.isValid() ? wxString::FromUTF8(config_.describe()) : tr(UVT::PORT_NOT_SET));
	portButton_->SetLabel(open ? tr(UVT::CLOSE_PORT_BTN) : tr(UVT::OPEN_PORT_BTN));
	portButton_->Enable(config_.isValid());
	DataEntry::SetEnabledRepainting(sendEntry_, open); // repaints behind its labels (see there)
	DataEntry::SetEnabledRepainting(sendButton_, open);
	SetStatusText(open ? wxString::Format(tr(UVT::STATUSBAR_PORT_OPEN_FMT), wxString::FromUTF8(config_.describe()))
		: tr(UVT::STATUSBAR_PORT_CLOSED), 1);
	Layout();
}

void MainWindow::openPort() {
	const std::string desc = config_.describe();
	MGP_TRACE_ARGS(desc);
	std::string error;
	if (!link_.open(config_, &error)) {
		wxMessageBox(wxString::Format(tr(UVT::PORT_OPEN_FAILED_FMT), wxString::FromUTF8(config_.port), wxString::FromUTF8(error)),
			tr(UVT::ERROR_TITLE), wxOK | wxICON_ERROR, this);
		return;
	}
	// A received message ends when the line is quiet for the inter-byte timeout (at least 5 ms).
	const int gapMs = (std::max)(static_cast<int>(config_.interByteTimeoutMs), 5);
	monitor_->start(gapMs);
	applyAutomation();
	recordEvent("port", "opened " + desc);
	Log::verbose("MainWindow::openPort(): listening on " + desc + ", gapMs=" + std::to_string(gapMs));
}

void MainWindow::closePort() {
	MGP_TRACE();
	stopPeriodic();
	monitor_->stop(); // joins the thread; queued messages are dropped
	link_.close();
	recordEvent("port", "closed " + config_.port);
	Log::verbose("MainWindow::closePort(): closed " + config_.port);
}

void MainWindow::onTogglePort(wxCommandEvent&) {
	MGP_TRACE();
	if (link_.isOpen()) closePort(); else openPort();
	updatePortControls();
}

void MainWindow::onSerialSettings(wxCommandEvent&) {
	MGP_TRACE();
	SerialConfigDialog dlg(this, config_);
	if (dlg.ShowModal() != wxID_OK) return;
	const bool wasOpen = link_.isOpen();
	if (wasOpen) closePort();
	config_ = dlg.config();
	AppSettings::set("serialPort", config_.toString());
	Log::verbose("MainWindow::onSerialSettings(): updated config=" + config_.describe());
	if (wasOpen && config_.isValid()) openPort();
	updatePortControls();
}

void MainWindow::onSend(wxCommandEvent&) {
	MGP_TRACE();
	if (!monitor_->isRunning()) {
		wxMessageBox(tr(UVT::SEND_NOT_OPEN), tr(UVT::ERROR_TITLE), wxOK | wxICON_INFORMATION, this);
		return;
	}
	std::vector<uint8_t> bytes;
	if (!sendEntry_->GetBytes(bytes) || bytes.empty()) return;
	MGP_TRACE_VALUES("sending", bytes);
	if (!monitor_->send(bytes)) printTraffic(Utils::Time::nowEpochMs(), tr(UVT::CONSOLE_TX), kErrorColour, bytes, tr(UVT::CONSOLE_QUEUE_FULL));
}

// ------------------------------------------------------------------------------------------------
// Serial console
// ------------------------------------------------------------------------------------------------

void MainWindow::printTraffic(uint64_t epochMs, const wxString& label, const wxColour& colour, const std::vector<uint8_t>& bytes, const wxString& note) {
	std::vector<Utils::Gui::ColouredText> pieces;
	if (consoleTime_->GetValue()) pieces.push_back({ wxString::FromUTF8(Utils::Time::toString(epochMs).substr(11)) + "  ", kTimeColour });
	pieces.push_back({ wxString::Format("%s (%d)  ", label, static_cast<int>(bytes.size())), colour });
	pieces.push_back({ wxString::FromUTF8(SerialData::display(bytes)), wxColour() });
	if (consoleHex_->GetValue() && !bytes.empty()) pieces.push_back({ "   | " + wxString::FromUTF8(Utils::Hex::bytesToString(bytes)), kTimeColour });
	if (!note.empty()) pieces.push_back({ "   " + note, kErrorColour });
	pieces.push_back({ "\n", wxColour() });
	Utils::Gui::appendToConsole(console_, pieces, kMaxConsoleLines, consoleFollow_->GetValue());
}

void MainWindow::onSerialEvents(std::vector<SerialMonitor::Event>& events) {
	MGP_TRACE_ARGS(events.size());
	using Kind = SerialMonitor::Kind;
	std::optional<Database::Transaction> transaction; // one write for the whole batch
	if (db_.isOpen()) transaction.emplace(db_);
	for (const SerialMonitor::Event& e : events) {
		switch (e.kind) {
		case Kind::Received:
			printTraffic(e.epochMs, tr(UVT::CONSOLE_RX), kRxColour, e.bytes);
			recordEvent("rx", Utils::Hex::bytesToString(e.bytes));
			break;
		case Kind::Sent:
			printTraffic(e.epochMs, tr(UVT::CONSOLE_TX), kTxColour, e.bytes);
			recordEvent("tx", Utils::Hex::bytesToString(e.bytes));
			break;
		case Kind::AutoReply:
			printTraffic(e.epochMs, wxString::Format(tr(UVT::CONSOLE_AUTO_REPLY_FMT), wxString::FromUTF8(e.source)), kAutoReplyColour, e.bytes);
			recordEvent("tx-auto", Utils::Hex::bytesToString(e.bytes));
			break;
		case Kind::Periodic:
			printTraffic(e.epochMs, wxString::Format(tr(UVT::CONSOLE_PERIODIC_FMT), wxString::FromUTF8(e.source)), kPeriodicColour, e.bytes);
			recordEvent("tx-periodic", Utils::Hex::bytesToString(e.bytes));
			break;
		case Kind::Error:
			if (e.bytes.empty()) // an auto reply that could not be built
				printTraffic(e.epochMs, tr(UVT::CONSOLE_TX), kErrorColour, e.bytes, wxString::Format(tr(UVT::CONSOLE_REPLY_FAILED_FMT), wxString::FromUTF8(e.source)));
			else
				printTraffic(e.epochMs, tr(UVT::CONSOLE_TX), kErrorColour, e.bytes, wxString::Format(tr(UVT::CONSOLE_WRITE_FAILED_FMT), SerialLink::resultName(e.result)));
			break;
		}
	}
	if (transaction) transaction->commit();
}

// ------------------------------------------------------------------------------------------------
// Auto replies and periodic messages
// ------------------------------------------------------------------------------------------------

void MainWindow::loadAutomation() {
	MGP_TRACE();
	autoReplies_.clear();
	periodic_.clear();
	const int replies = AppSettings::getInt("autoReply.count", 0);
	for (int i = 0; i < replies; ++i)
		if (auto r = SerialData::autoReplyFromString(AppSettings::getString("autoReply." + std::to_string(i)))) autoReplies_.push_back(*r);
	const int periodic = AppSettings::getInt("periodic.count", 0);
	for (int i = 0; i < periodic; ++i)
		if (auto p = SerialData::periodicFromString(AppSettings::getString("periodic." + std::to_string(i)))) periodic_.push_back(*p);
	MGP_TRACE_VALUES("loaded automation", autoReplies_.size(), periodic_.size());
}

void MainWindow::saveAutomation() {
	MGP_TRACE_ARGS(autoReplies_.size(), periodic_.size());
	AppSettings::setInt("autoReply.count", static_cast<int>(autoReplies_.size()));
	for (size_t i = 0; i < autoReplies_.size(); ++i) AppSettings::set("autoReply." + std::to_string(i), SerialData::toString(autoReplies_[i]));
	AppSettings::setInt("periodic.count", static_cast<int>(periodic_.size()));
	for (size_t i = 0; i < periodic_.size(); ++i) AppSettings::set("periodic." + std::to_string(i), SerialData::toString(periodic_[i]));
}

void MainWindow::updateAutomationSummary() {
	auto summary = [](wxStaticText* info, auto const& list) {
		int enabled = 0;
		for (const auto& item : list) enabled += item.enabled ? 1 : 0;
		info->SetLabel(wxString::Format(tr(UVT::AUTOMATION_COUNT_FMT), enabled, static_cast<int>(list.size())));
	};
	summary(autoRepliesInfo_, autoReplies_);
	summary(periodicInfo_, periodic_);
	Layout();
}

void MainWindow::onEditAutomation(bool periodicPage) {
	MGP_TRACE_ARGS(periodicPage);
	AutomationDialog dlg(this, autoReplies_, periodic_, periodicPage ? AutomationDialog::Page::Periodic : AutomationDialog::Page::AutoReplies);
	if (dlg.ShowModal() != wxID_OK) return;
	autoReplies_ = dlg.autoReplies();
	periodic_ = dlg.periodic();
	saveAutomation();
	updateAutomationSummary();
	applyAutomation();
	Log::verbose("MainWindow: automation updated (autoReplies=" + std::to_string(autoReplies_.size())
		+ ", periodic=" + std::to_string(periodic_.size()) + ")");
}

void MainWindow::stopPeriodic() {
	if (periodicRuns_.empty()) return;
	MGP_TRACE_ARGS(periodicRuns_.size());
	for (auto& run : periodicRuns_) run->timer->Stop();
	periodicRuns_.clear();
}

void MainWindow::applyAutomation() {
	MGP_TRACE();
	if (!monitor_->isRunning()) return; // applied when the port opens
	monitor_->setAutoReplies(autoRepliesOn_->GetValue() ? autoReplies_ : std::vector<SerialData::AutoReplyRule>());
	stopPeriodic();
	if (!periodicOn_->GetValue()) return;
	const uint64_t now = Utils::Time::nowMonotonicMs();
	for (const SerialData::PeriodicMessage& p : periodic_) {
		if (!p.enabled) continue;
		auto run = std::make_unique<PeriodicRun>();
		run->name = p.name;
		run->generator = SerialData::MessageGenerator(p.message);
		run->generator.restart(now);
		PeriodicRun* raw = run.get();
		run->timer = std::make_unique<FunctionTimer>([this, raw] { sendPeriodic(*raw); });
		run->timer->Start((std::max)(p.periodMs, 10));
		periodicRuns_.push_back(std::move(run));
	}
	Log::verbose("MainWindow::applyAutomation(): activePeriodic=" + std::to_string(periodicRuns_.size()));
}

void MainWindow::sendPeriodic(PeriodicRun& run) {
	const SerialData::BuildResult r = run.generator.next(Utils::Time::nowMonotonicMs());
	if (!r.ok() || r.bytes.empty()) {
		run.timer->Stop(); // would fail every time: report once
		Log::warning("MainWindow::sendPeriodic(): failed building message '" + run.name + "'");
		printTraffic(Utils::Time::nowEpochMs(), tr(UVT::CONSOLE_TX), kErrorColour, {}, wxString::Format(tr(UVT::CONSOLE_PERIODIC_FAILED_FMT), wxString::FromUTF8(run.name)));
		return;
	}
	if (!monitor_->send(r.bytes, SerialMonitor::Kind::Periodic, run.name))
		printTraffic(Utils::Time::nowEpochMs(), tr(UVT::CONSOLE_TX), kErrorColour, r.bytes, tr(UVT::CONSOLE_QUEUE_FULL));
}

// ------------------------------------------------------------------------------------------------
// Database
// ------------------------------------------------------------------------------------------------

void MainWindow::recordEvent(const std::string& kind, const std::string& text) {
	MGP_TRACE_ARGS(kind, text);
	if (!db_.isOpen()) return;
	Database::Statement ins(db_, "INSERT INTO events(kind, text) VALUES(?, ?)");
	ins.bind(1, kind).bind(2, text);
	ins.run();
}

// ------------------------------------------------------------------------------------------------
// Log view
// ------------------------------------------------------------------------------------------------

void MainWindow::onLogTimer(wxTimerEvent&) {
	const std::vector<std::string> lines = Log::takePendingLines();
	if (lines.empty()) return;
	if (logViewer_) logViewer_->addLines(lines);
}

// ------------------------------------------------------------------------------------------------
// Theme / language / log window
// ------------------------------------------------------------------------------------------------

MainWindow::ApplyChoice MainWindow::askHowToApply(const wxString& title) {
	wxMessageDialog ask(this, tr(UVT::APPLY_CHOICE_MSG), title, wxYES_NO | wxCANCEL | wxHELP | wxICON_QUESTION);
	ask.SetYesNoCancelLabels(tr(UVT::RESTART_NOW_BTN), tr(UVT::USE_NOW_BTN), tr(UVT::CANCEL_BTN));
	ask.SetHelpLabel(tr(UVT::SAVE_FOR_NEXT_START_BTN));
	switch (ask.ShowModal()) {
	case wxID_YES:  return ApplyChoice::RestartNow;
	case wxID_NO:   return ApplyChoice::UseNow;
	case wxID_HELP: return ApplyChoice::NextStart;
	default:        return ApplyChoice::Cancel;
	}
}

bool MainWindow::restartApplication() {
	MGP_TRACE();
	const wxString exe = wxStandardPaths::Get().GetExecutablePath();
	if (exe.empty() || wxExecute("\"" + exe + "\"", wxEXEC_ASYNC) == 0) {
		Log::error("MainWindow::restartApplication(): failed launching '" + exe.utf8_string() + "'");
		return false;
	}
	Close(true);
	return true;
}

void MainWindow::onTheme(wxCommandEvent&) {
	MGP_TRACE();
	wxDialog dlg(this, wxID_ANY, tr(UVT::THEME_TITLE));
	auto* top = new wxBoxSizer(wxVERTICAL);
	auto* grid = new wxFlexGridSizer(2, dlg.FromDIP(12), dlg.FromDIP(16));

	// Theme: System / Light / Dark
	grid->Add(new wxStaticText(&dlg, wxID_ANY, tr(UVT::THEME_TITLE) + ":"), 0, wxALIGN_CENTER_VERTICAL);
	auto* themeRow = new wxBoxSizer(wxHORIZONTAL);
	auto* rbSystem = new wxRadioButton(&dlg, wxID_ANY, "System", wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
	auto* rbLight = new wxRadioButton(&dlg, wxID_ANY, tr(UVT::THEME_LIGHT));
	auto* rbDark = new wxRadioButton(&dlg, wxID_ANY, tr(UVT::THEME_DARK));
	const std::string curTheme = Theme::savedChoice();
	(curTheme == "system" ? rbSystem : curTheme == "dark" ? rbDark : rbLight)->SetValue(true);
	themeRow->Add(rbSystem, 0, wxRIGHT, dlg.FromDIP(14));
	themeRow->Add(rbLight, 0, wxRIGHT, dlg.FromDIP(14));
	themeRow->Add(rbDark, 0);
	grid->Add(themeRow, 0, wxALIGN_CENTER_VERTICAL);

	// Colour tone: 8 Reactor Control / UiKit circular swatches (Plain = no tint)
	grid->Add(new wxStaticText(&dlg, wxID_ANY, "Colour tone:"), 0, wxALIGN_CENTER_VERTICAL);
	int chosenTone = Theme::toneIndex();
	auto* picker = new wxPanel(&dlg, wxID_ANY, wxDefaultPosition, dlg.FromDIP(wxSize(68 * Theme::kTones, 76)), wxFULL_REPAINT_ON_RESIZE);
	picker->SetBackgroundStyle(wxBG_STYLE_PAINT);
	picker->SetCursor(wxCursor(wxCURSOR_HAND));
	auto* previewLbl = new wxStaticText(&dlg, wxID_ANY, wxString::FromUTF8("  Sample Accent & Background  "));
	auto currentDarkMode = [&]() {
		if (rbDark->GetValue()) return true;
		if (rbLight->GetValue()) return false;
#if wxCHECK_VERSION(3, 3, 0)
		return wxSystemSettings::GetAppearance().IsSystemDark();
#else
		return false;
#endif
	};
	auto refreshPreview = [&]() {
		const bool dk = currentDarkMode();
		Theme::applyToneColours(&dlg, chosenTone, dk);
		previewLbl->SetBackgroundColour(chosenTone == 0 ? Theme::accentColour(Theme::accentIndex()) : Theme::toneSwatch(chosenTone));
		previewLbl->SetForegroundColour(*wxWHITE);
		previewLbl->Refresh();
		picker->Refresh();
	};
	rbSystem->Bind(wxEVT_RADIOBUTTON, [&](wxCommandEvent&) { refreshPreview(); });
	rbLight->Bind(wxEVT_RADIOBUTTON, [&](wxCommandEvent&) { refreshPreview(); });
	rbDark->Bind(wxEVT_RADIOBUTTON, [&](wxCommandEvent&) { refreshPreview(); });
	picker->Bind(wxEVT_PAINT, [picker, &chosenTone, &currentDarkMode](wxPaintEvent&) {
		wxAutoBufferedPaintDC dc(picker);
		const bool dk = currentDarkMode();
		dc.SetBackground(wxBrush(Theme::surfaceBg(chosenTone, dk)));
		dc.Clear();
		std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
		if (!gc) return;
		const double cell = picker->FromDIP(68), d = picker->FromDIP(36);
		for (int i = 0; i < Theme::kTones; ++i) {
			const double x = i * cell + (cell - d) / 2, y = picker->FromDIP(6);
			const wxColour sw = Theme::toneSwatch(i);
			if (i == chosenTone) {
				gc->SetPen(wxPen(sw, picker->FromDIP(3)));
				gc->SetBrush(*wxTRANSPARENT_BRUSH);
				gc->DrawEllipse(x - picker->FromDIP(5), y - picker->FromDIP(5), d + picker->FromDIP(10), d + picker->FromDIP(10));
			}
			gc->SetPen(*wxTRANSPARENT_PEN);
			gc->SetBrush(wxBrush(sw));
			gc->DrawEllipse(x, y, d, d);
			const wxColour fg = Theme::inkFg(chosenTone, dk);
			gc->SetFont(i == chosenTone ? picker->GetFont().Bold() : picker->GetFont(), fg);
			double tw = 0, th = 0;
			const wxString name(Theme::toneName(i));
			gc->GetTextExtent(name, &tw, &th);
			gc->DrawText(name, i * cell + (cell - tw) / 2, y + d + picker->FromDIP(8));
		}
	});
	picker->Bind(wxEVT_LEFT_UP, [picker, &chosenTone, &refreshPreview](wxMouseEvent& e) {
		const int i = e.GetX() / picker->FromDIP(68);
		if (i < 0 || i >= Theme::kTones || i == chosenTone) return;
		chosenTone = i;
		refreshPreview();
	});
	grid->Add(picker, 0, wxALIGN_CENTER_VERTICAL);

	grid->Add(new wxStaticText(&dlg, wxID_ANY, "Preview:"), 0, wxALIGN_CENTER_VERTICAL);
	grid->Add(previewLbl, 0, wxALIGN_CENTER_VERTICAL);

	top->Add(grid, 0, wxALL, dlg.FromDIP(16));
	top->Add(dlg.CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxALL, dlg.FromDIP(12));
	dlg.SetSizerAndFit(top);
	refreshPreview();
	dlg.CentreOnParent();
	if (dlg.ShowModal() != wxID_OK) return;

	const std::string newChoice = rbSystem->GetValue() ? "system" : rbDark->GetValue() ? "dark" : "light";
	const bool dark = currentDarkMode();
	const ApplyChoice how = askHowToApply(tr(UVT::THEME_TITLE));
	if (how == ApplyChoice::Cancel) return;
	Theme::saveChoice(newChoice);
	Theme::setTone(chosenTone);
	Log::verbose("MainWindow::onTheme(): choice=" + newChoice + ", tone=" + std::string(Theme::toneName(chosenTone))
		+ ", apply=" + std::to_string(static_cast<int>(how)));
	if (how == ApplyChoice::RestartNow) restartApplication();
	else if (how == ApplyChoice::UseNow) {
		if (!Theme::switchNow(dark))
			wxMessageBox(tr(UVT::THEME_PARTIAL_MSG), tr(UVT::THEME_TITLE), wxOK | wxICON_INFORMATION, this);
		if (logViewer_) logViewer_->refreshThemeColours();
	}
}

void MainWindow::onLanguage(wxCommandEvent&) {
	MGP_TRACE();
	const std::vector<I18n::Language> languages = I18n::available();
	wxArrayString names;
	int current = 0;
	for (size_t i = 0; i < languages.size(); ++i) {
		names.Add(languages[i].displayName);
		if (languages[i].code == I18n::current()) current = static_cast<int>(i);
	}
	wxSingleChoiceDialog dlg(this, tr(UVT::LANGUAGE_PROMPT), tr(UVT::LANGUAGE_TITLE), names);
	dlg.SetSelection(current);
	if (dlg.ShowModal() != wxID_OK) return;
	const std::string code = languages[static_cast<size_t>(dlg.GetSelection())].code;

	// Check the file now (then go back to the current language, so the question stays readable).
	const std::string previous = I18n::current();
	if (!I18n::load(code)) {
		I18n::load(previous);
		wxMessageBox(wxString::Format(tr(UVT::LANGUAGE_LOAD_FAILED_FMT), wxString::FromUTF8(code)), tr(UVT::ERROR_TITLE), wxOK | wxICON_ERROR, this);
		return;
	}
	I18n::load(previous);

	const ApplyChoice how = askHowToApply(tr(UVT::LANGUAGE_TITLE));
	if (how == ApplyChoice::Cancel) return;
	AppSettings::set("language", code);
	Log::verbose("MainWindow::onLanguage(): code=" + code + ", apply=" + std::to_string(static_cast<int>(how)));
	if (how == ApplyChoice::RestartNow) { restartApplication(); return; }
	if (how == ApplyChoice::UseNow) {
		// Menus and windows opened from now on use it; this window's other labels change at the next start.
		I18n::load(code);
		buildMenus();
	}
}

void MainWindow::onShowLogs(wxCommandEvent&) {
	MGP_TRACE();
	if (!logViewer_) return;
	logViewer_->syncLevelChoice();
	logViewer_->refreshThemeColours();
	logViewer_->Show();
	if (logViewer_->IsIconized()) logViewer_->Iconize(false);
	logViewer_->Raise();
}

void MainWindow::onOpenDataFolder(wxCommandEvent&) {
	MGP_TRACE();
	wxLaunchDefaultApplication(DataDir::wx());
}

// ------------------------------------------------------------------------------------------------
// Help
// ------------------------------------------------------------------------------------------------

void MainWindow::onVersionInfo(wxCommandEvent&) {
	wxString channel;
	switch (GetBuildChannel()) {
	case AppBuildChannel::Development:      channel = tr(UVT::BUILD_DEVELOPMENT); break;
	case AppBuildChannel::ReleaseCandidate: channel = tr(UVT::BUILD_RELEASE_CANDIDATE); break;
	default:                                channel = tr(UVT::BUILD_FINAL); break;
	}
	wxString text = wxString::Format(tr(UVT::VERSION_INFO_FMT), wxString::FromUTF8(GetAppVersion()), GetBuildNumber(),
		wxString::FromUTF8(GetBuildDate()), channel, wxString::FromUTF8(GetGitDescribe()), DataDir::wx());
	text << "\n\n" << tr(UVT::VERSION_HISTORY_HEADER) << "\n";
	for (const AppVersionHistoryEntry& e : kAppVersionHistory) {
		text << "\n" << e.version << "  (" << e.date << ")\n";
		std::istringstream notes(e.notes);
		std::string line;
		while (std::getline(notes, line)) text << "  - " << wxString::FromUTF8(line) << "\n";
	}
	wxDialog dlg(this, wxID_ANY, tr(UVT::VERSION_INFO_TITLE), wxDefaultPosition, wxSize(640, 480), wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
	auto* sizer = new wxBoxSizer(wxVERTICAL);
	sizer->Add(new wxTextCtrl(&dlg, wxID_ANY, text, wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY), 1, wxEXPAND | wxALL, 10);
	sizer->Add(dlg.CreateStdDialogButtonSizer(wxOK), 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
	dlg.SetSizer(sizer);
	dlg.ShowModal();
}

void MainWindow::onAbout(wxCommandEvent&) {
	AboutDialog dialog(this, db_.isOpen() ? wxString(DataDir::file("events.db").wstring()) : wxString());
	dialog.ShowModal();
}

void MainWindow::onClose(wxCloseEvent& event) {
	MGP_TRACE();
	Log::verbose("MainWindow::onClose(): shutting down");
	logTimer_.Stop();
	stopPeriodic();
	if (monitor_) monitor_->stop();
	link_.close();
	AppSettings::set("send.format", SerialData::formatKey(sendEntry_->GetFormat()));
	AppSettings::set("send.text", sendEntry_->GetText().utf8_string());
	recordEvent("app", "closed");
	db_.close();
	if (logViewer_) {
		logViewer_->Destroy();
		logViewer_ = nullptr;
	}
	event.Skip(); // default handling destroys the window
}
