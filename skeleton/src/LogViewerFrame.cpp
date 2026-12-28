/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LGPL-3.0-or-later
 * This file is part of Template App - see COPYING and COPYING.LESSER.
 */

#include "LogViewerFrame.h"
#include "AppSettings.h"
#include "Log.h"
#include "Theme.h"

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/clipbrd.h>
#include <wx/dataobj.h>
#include <wx/dc.h>
#include <wx/dcclient.h>
#include <wx/filedlg.h>
#include <wx/ffile.h>
#include <wx/menu.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/splitter.h>
#include <wx/srchctrl.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/vlbox.h>
#include <wx/wrapsizer.h>

#include <algorithm>

namespace {
	const char kFilterLevels[] = { 'E', 'W', 'I', 'D', 'V', 'T' };

	wxColour levelColour(char lv) {
		switch (lv) {
		case 'E': return Theme::readable(wxColour(190, 24, 48), wxColour(255, 107, 127));
		case 'W': return Theme::readable(wxColour(176, 98, 0), wxColour(245, 166, 35));
		case 'I': return Theme::readable(wxColour(24, 104, 200), wxColour(110, 178, 255));
		case 'D': return Theme::readable(wxColour(13, 136, 120), wxColour(74, 212, 188));
		case 'V': return Theme::readable(wxColour(114, 72, 190), wxColour(186, 152, 255));
		default:  return Theme::readable(wxColour(105, 115, 128), wxColour(156, 166, 178));
		}
	}

	wxColour mixColour(const wxColour& a, const wxColour& b, double t) {
		const auto lerp = [t](unsigned char x, unsigned char y) -> unsigned char {
			return static_cast<unsigned char>(x + (y - x) * t);
		};
		return wxColour(lerp(a.Red(), b.Red()), lerp(a.Green(), b.Green()), lerp(a.Blue(), b.Blue()));
	}

	int findNoCase(const wxString& hay, const wxString& needle, size_t from = 0) {
		if (needle.empty()) return wxNOT_FOUND;
		const wxString h = hay.Lower();
		const wxString n = needle.Lower();
		const size_t p = h.find(n, from);
		return p == std::string::npos ? wxNOT_FOUND : static_cast<int>(p);
	}

	wxString flattenOneLine(const wxString& s) {
		wxString out = s;
		out.Replace("\r\n", " | ");
		out.Replace("\n", " | ");
		out.Replace("\t", "    ");
		return out;
	}

	enum {
		ID_COPY_LINE = wxID_HIGHEST + 8400,
		ID_COPY_SHOWN,
		ID_TOGGLE_MARK,
		ID_ONLY_LEVEL,
		ID_HIDE_LEVEL,
		ID_SHOW_ALL_LEVELS,
		ID_EXPORT_SHOWN,
		ID_EXPORT_ALL,
		ID_CLEAR_LOGS
	};
}

class LogRowList : public wxVListBox {
public:
	explicit LogRowList(LogViewerFrame* owner, wxWindow* parent,
		std::function<void(size_t, const wxPoint&)> onMenu,
		std::function<void(int)> onSelect)
		: wxVListBox(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLB_SINGLE | wxBORDER_NONE),
		  owner_(owner),
		  onMenu_(std::move(onMenu)),
		  onSelect_(std::move(onSelect)) {
		mono_ = wxFont(9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
		Bind(wxEVT_LISTBOX, [this](wxCommandEvent& e) {
			if (onSelect_) onSelect_(e.GetSelection());
		});
		Bind(wxEVT_CONTEXT_MENU, [this](wxContextMenuEvent& e) {
			wxPoint pt = e.GetPosition() == wxDefaultPosition ? wxPoint(12, 12) : ScreenToClient(e.GetPosition());
			const int hit = VirtualHitTest(pt.y);
			if (hit != wxNOT_FOUND) SetSelection(hit);
			if (onMenu_ && GetSelection() != wxNOT_FOUND) {
				onMenu_(static_cast<size_t>(GetSelection()), pt);
			}
		});
	}

	void applyTheme() {
		SetBackgroundColour(Theme::paperBg(Theme::toneIndex(), Theme::activeDark()));
		SetForegroundColour(Theme::inkFg(Theme::toneIndex(), Theme::activeDark()));
		Refresh();
	}

private:
	LogViewerFrame* owner_;
	wxFont mono_;
	std::function<void(size_t, const wxPoint&)> onMenu_;
	std::function<void(int)> onSelect_;

	wxCoord OnMeasureItem(size_t) const override {
		wxClientDC dc(const_cast<LogRowList*>(this));
		dc.SetFont(mono_);
		return dc.GetCharHeight() + FromDIP(6);
	}

	void OnDrawBackground(wxDC& dc, const wxRect& rect, size_t n) const override {
		const wxColour paper = Theme::paperBg(Theme::toneIndex(), Theme::activeDark());
		wxColour bg = paper;
		if (n < owner_->shownCount()) {
			const auto& e = owner_->entryAtRow(n);
			if (e.level == 'E') bg = mixColour(paper, levelColour('E'), 0.12);
			else if (e.level == 'W') bg = mixColour(paper, levelColour('W'), 0.09);
		}
		if (IsSelected(n)) bg = mixColour(paper, Theme::accent(), 0.25);
		dc.SetBrush(wxBrush(bg));
		dc.SetPen(*wxTRANSPARENT_PEN);
		dc.DrawRectangle(rect);

		if (n < owner_->shownCount() && owner_->isMarked(owner_->entryAtRow(n).seq)) {
			dc.SetBrush(wxBrush(Theme::accent()));
			dc.DrawRectangle(rect.x, rect.y, FromDIP(4), rect.height);
		}
	}

	void OnDrawItem(wxDC& dc, const wxRect& rect, size_t n) const override {
		if (n >= owner_->shownCount()) return;
		const auto& e = owner_->entryAtRow(n);
		dc.SetFont(mono_);
		const int ch = std::max(6, dc.GetTextExtent("0").x);
		const int y = rect.y + (rect.height - dc.GetCharHeight()) / 2;
		int x = rect.x + FromDIP(8);

		const wxColour muted = Theme::readable(wxColour(105, 115, 128), wxColour(156, 166, 178));
		dc.SetTextForeground(muted);
		dc.DrawText(e.timeText, x, y);
		x += ch * 13 + FromDIP(8);

		const wxColour lc = levelColour(e.level);
		dc.SetTextForeground(lc);
		dc.DrawText(LogViewerFrame::levelTitle(e.level), x, y);
		x += ch * 8 + FromDIP(8);

		const int avail = rect.GetRight() - x - FromDIP(6);
		if (avail <= 0) return;

		const wxString shown = wxControl::Ellipsize(flattenOneLine(e.message), dc, wxELLIPSIZE_END, avail);
		const wxString& q = owner_->searchText();
		if (!q.empty()) {
			const wxColour paper = Theme::paperBg(Theme::toneIndex(), Theme::activeDark());
			dc.SetBrush(wxBrush(mixColour(paper, levelColour('W'), 0.40)));
			dc.SetPen(*wxTRANSPARENT_PEN);
			for (int at = findNoCase(shown, q); at != wxNOT_FOUND;
			     at = findNoCase(shown, q, static_cast<size_t>(at) + q.length())) {
				const int x0 = dc.GetTextExtent(shown.Left(at)).x;
				const int w = dc.GetTextExtent(shown.Mid(at, q.length())).x;
				dc.DrawRectangle(x + x0, rect.y + FromDIP(1), w, rect.height - FromDIP(2));
			}
		}

		dc.SetTextForeground(e.level == 'E' ? lc : Theme::inkFg(Theme::toneIndex(), Theme::activeDark()));
		dc.DrawText(shown, x, y);
	}
};

LogViewerFrame::LogViewerFrame(wxWindow* parent, const wxString& title)
	: wxFrame(parent, wxID_ANY, title, wxDefaultPosition, wxSize(1000, 560)) {
	auto* mainPanel = new wxPanel(this);
	auto* mainSizer = new wxBoxSizer(wxVERTICAL);

	auto* bar = new wxWrapSizer(wxHORIZONTAL, wxWRAPSIZER_DEFAULT_FLAGS);
	searchBox_ = new wxSearchCtrl(mainPanel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(FromDIP(210), -1));
	searchBox_->ShowCancelButton(true);
	searchBox_->SetDescriptiveText("Search the log");
	bar->Add(searchBox_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(6));

	onlyMatchingChk_ = new wxCheckBox(mainPanel, wxID_ANY, "Only matching lines");
	bar->Add(onlyMatchingChk_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(12));

	for (char lv : kFilterLevels) {
		auto* chk = new wxCheckBox(mainPanel, wxID_ANY, levelTitle(lv));
		chk->SetValue(true);
		chk->SetForegroundColour(levelColour(lv));
		chk->Bind(wxEVT_CHECKBOX, [this, lv](wxCommandEvent& e) {
			if (e.IsChecked()) hiddenLevels_.erase(lv);
			else hiddenLevels_.insert(lv);
			rebuildShown(false);
		});
		levelChecks_.push_back({ lv, chk });
		bar->Add(chk, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(6));
	}

	bar->Add(new wxStaticText(mainPanel, wxID_ANY, "Level:"), 0, wxALIGN_CENTER_VERTICAL | wxLEFT | wxRIGHT, FromDIP(4));
	wxArrayString lvlChoices;
	for (int l = static_cast<int>(LogLevel::None); l <= static_cast<int>(LogLevel::Trace); ++l) {
		lvlChoices.Add(Log::levelName(static_cast<LogLevel>(l)));
	}
	levelChoice_ = new wxChoice(mainPanel, wxID_ANY, wxDefaultPosition, wxDefaultSize, lvlChoices);
	syncLevelChoice();
	levelChoice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent& e) {
		const int idx = e.GetSelection();
		if (idx < static_cast<int>(LogLevel::None) || idx > static_cast<int>(LogLevel::Trace)) return;
		const auto chosen = static_cast<LogLevel>(idx);
		Log::setLevel(chosen);
		AppSettings::setInt("logLevel", idx);
		Log::info(std::string("Log level set to ") + Log::levelName(chosen));
	});
	bar->Add(levelChoice_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(10));

	pauseBtn_ = new wxButton(mainPanel, wxID_ANY, "Pause");
	pauseBtn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { setPaused(!paused_); });
	bar->Add(pauseBtn_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(6));

	auto* exportBtn = new wxButton(mainPanel, wxID_ANY, "Export...");
	exportBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { exportLines(true); });
	bar->Add(exportBtn, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(6));

	auto* clearBtn = new wxButton(mainPanel, wxID_ANY, "Clear");
	clearBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { clearLogs(); });
	bar->Add(clearBtn, 0, wxALIGN_CENTER_VERTICAL);

	mainSizer->Add(bar, 0, wxEXPAND | wxALL, FromDIP(6));

	splitter_ = new wxSplitterWindow(mainPanel, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxSP_LIVE_UPDATE | wxSP_3DSASH);
	splitter_->SetMinimumPaneSize(FromDIP(60));
	splitter_->SetSashGravity(1.0);

	rowList_ = new LogRowList(
		this,
		splitter_,
		[this](size_t row, const wxPoint& pt) { showRowMenu(row, pt); },
		[this](int sel) {
			if (sel < 0 || static_cast<size_t>(sel) >= shown_.size()) return;
			const Entry& e = entryAtRow(static_cast<size_t>(sel));
			detailCtrl_->SetValue(e.rawLine);
		});

	detailCtrl_ = new wxTextCtrl(splitter_, wxID_ANY,
		"Click a line to see it here in full. Right-click a line for copy, bookmarks and filters.",
		wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2 | wxBORDER_NONE);
	detailCtrl_->SetFont(wxFont(9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL));

	splitter_->SplitHorizontally(rowList_, detailCtrl_, -FromDIP(110));
	mainSizer->Add(splitter_, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(6));

	statusLbl_ = new wxStaticText(mainPanel, wxID_ANY, "Live: following the newest line  |  0 of 0 lines shown");
	mainSizer->Add(statusLbl_, 0, wxEXPAND | wxALL, FromDIP(6));

	mainPanel->SetSizer(mainSizer);

	searchBox_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
		search_ = searchBox_->GetValue();
		if (onlyMatching_) rebuildShown(false);
		else rowList_->Refresh();
	});
	searchBox_->Bind(wxEVT_SEARCHCTRL_CANCEL_BTN, [this](wxCommandEvent&) {
		searchBox_->Clear();
		search_.clear();
		if (onlyMatching_) rebuildShown(false);
		else rowList_->Refresh();
	});
	onlyMatchingChk_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent& e) {
		onlyMatching_ = e.IsChecked();
		rebuildShown(false);
	});

	Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& e) {
		if (e.CanVeto()) {
			e.Veto();
			Hide();
		} else {
			e.Skip();
		}
	});

	refreshThemeColours();
	CentreOnParent();
}

LogViewerFrame::Entry LogViewerFrame::parseLine(uint64_t seq, const std::string& raw) {
	Entry e;
	e.seq = seq;
	e.rawLine = wxString::FromUTF8(raw);

	// Typical format from Log.cpp: "2026-11-21 19:14:55.109 [I] [7272] message"
	const wxString& line = e.rawLine;
	if (line.length() >= 23 && line[10] == ' ' && line[19] == '.') {
		e.timeText = line.Mid(11, 12);
	} else {
		e.timeText = line.Left(12);
	}

	const int br = line.Find(" [");
	if (br != wxNOT_FOUND && br + 3 < static_cast<int>(line.length()) && line[br + 3] == ']') {
		e.level = static_cast<char>(line[br + 2].GetValue() & 0xFF);
		wxString rest = line.Mid(br + 4).Trim(false);
		if (rest.StartsWith("[")) {
			const int endTid = rest.Find(']');
			if (endTid != wxNOT_FOUND) rest = rest.Mid(endTid + 1).Trim(false);
		}
		e.message = rest;
	} else {
		e.message = line;
	}
	return e;
}

wxString LogViewerFrame::levelTitle(char lv) {
	switch (lv) {
	case 'E': return "Error";
	case 'W': return "Warning";
	case 'I': return "Info";
	case 'D': return "Debug";
	case 'V': return "Verbose";
	case 'T': return "Trace";
	default:  return "App";
	}
}

bool LogViewerFrame::passesFilter(const Entry& e) const {
	if (hiddenLevels_.count(e.level)) return false;
	if (onlyMatching_ && !search_.empty()) {
		if (findNoCase(e.rawLine, search_) == wxNOT_FOUND) return false;
	}
	return true;
}

void LogViewerFrame::addLines(const std::vector<std::string>& rawLines) {
	if (rawLines.empty()) return;
	for (const std::string& raw : rawLines) {
		Entry e = parseLine(nextSeq_++, raw);
		if (paused_) {
			queuedWhilePaused_.push_back(std::move(e));
		} else {
			items_.push_back(std::move(e));
			while (items_.size() > kMaxEntries) items_.pop_front();
		}
	}
	if (!paused_) {
		rebuildShown(true);
	} else {
		updateStatus();
	}
}

void LogViewerFrame::clearLogs() {
	items_.clear();
	queuedWhilePaused_.clear();
	shown_.clear();
	marks_.clear();
	rowList_->SetItemCount(0);
	detailCtrl_->SetValue("Click a line to see it here in full. Right-click a line for copy, bookmarks and filters.");
	updateStatus();
	rowList_->Refresh();
}

void LogViewerFrame::syncLevelChoice() {
	if (!levelChoice_) return;
	const int idx = static_cast<int>(Log::level());
	if (idx >= 0 && idx < static_cast<int>(levelChoice_->GetCount())) {
		levelChoice_->SetSelection(idx);
	}
}

void LogViewerFrame::refreshThemeColours() {
	const int tone = Theme::toneIndex();
	const bool dark = Theme::activeDark();
	Theme::applyToneColours(this, tone, dark);
	if (rowList_) rowList_->applyTheme();
	if (detailCtrl_) {
		detailCtrl_->SetBackgroundColour(Theme::paperBg(tone, dark));
		detailCtrl_->SetForegroundColour(Theme::inkFg(tone, dark));
	}
	for (auto& [lv, chk] : levelChecks_) {
		if (chk) chk->SetForegroundColour(levelColour(lv));
	}
	Refresh();
}

const LogViewerFrame::Entry& LogViewerFrame::entryAtRow(size_t row) const {
	static const Entry kEmpty;
	if (row >= shown_.size()) return kEmpty;
	const size_t idx = shown_[row];
	return idx < items_.size() ? items_[idx] : kEmpty;
}

void LogViewerFrame::rebuildShown(bool scrollToBottom) {
	shown_.clear();
	for (size_t i = 0; i < items_.size(); ++i) {
		if (passesFilter(items_[i])) shown_.push_back(i);
	}
	rowList_->SetItemCount(shown_.size());
	if (scrollToBottom && !shown_.empty()) {
		rowList_->ScrollToRow(shown_.size() - 1);
	}
	rowList_->Refresh();
	updateStatus();
}

void LogViewerFrame::setPaused(bool pause) {
	paused_ = pause;
	if (!paused_ && !queuedWhilePaused_.empty()) {
		for (auto& e : queuedWhilePaused_) {
			items_.push_back(std::move(e));
			while (items_.size() > kMaxEntries) items_.pop_front();
		}
		queuedWhilePaused_.clear();
		rebuildShown(true);
	}
	if (pauseBtn_) pauseBtn_->SetLabel(paused_ ? "Resume" : "Pause");
	updateStatus();
}

void LogViewerFrame::updateStatus() {
	if (!statusLbl_) return;
	if (paused_) {
		statusLbl_->SetLabel(wxString::Format("Paused (%zu queued)  |  %zu of %zu lines shown",
			queuedWhilePaused_.size(), shown_.size(), items_.size()));
	} else {
		statusLbl_->SetLabel(wxString::Format("Live: following the newest line  |  %zu of %zu lines shown",
			shown_.size(), items_.size()));
	}
}

void LogViewerFrame::exportLines(bool onlyShown) {
	wxFileDialog dlg(this, "Export logs", "", "app_log.txt", "Text files (*.txt)|*.txt",
		wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
	if (dlg.ShowModal() != wxID_OK) return;
	wxFFile f(dlg.GetPath(), "w");
	if (!f.IsOpened()) return;
	if (onlyShown) {
		for (size_t idx : shown_) {
			if (idx < items_.size()) f.Write(items_[idx].rawLine + "\n");
		}
	} else {
		for (const auto& e : items_) f.Write(e.rawLine + "\n");
	}
}

void LogViewerFrame::showRowMenu(size_t row, const wxPoint& pos) {
	if (row >= shown_.size()) return;
	const Entry& e = entryAtRow(row);
	wxMenu m;
	m.Append(ID_COPY_LINE, "Copy line");
	m.Append(ID_COPY_SHOWN, "Copy all shown");
	m.AppendSeparator();
	m.Append(ID_TOGGLE_MARK, isMarked(e.seq) ? "Remove bookmark" : "Bookmark line");
	m.AppendSeparator();
	m.Append(ID_ONLY_LEVEL, "Show only " + levelTitle(e.level));
	m.Append(ID_HIDE_LEVEL, "Hide " + levelTitle(e.level));
	m.Append(ID_SHOW_ALL_LEVELS, "Show all levels");
	m.AppendSeparator();
	m.Append(ID_EXPORT_SHOWN, "Export shown...");
	m.Append(ID_EXPORT_ALL, "Export all...");
	m.Append(ID_CLEAR_LOGS, "Clear logs");

	const int id = rowList_->GetPopupMenuSelectionFromUser(m, pos);
	if (id == ID_COPY_LINE) {
		if (wxTheClipboard->Open()) {
			wxTheClipboard->SetData(new wxTextDataObject(e.rawLine));
			wxTheClipboard->Close();
		}
	} else if (id == ID_COPY_SHOWN) {
		wxString all;
		for (size_t idx : shown_) {
			if (idx < items_.size()) all << items_[idx].rawLine << "\n";
		}
		if (wxTheClipboard->Open()) {
			wxTheClipboard->SetData(new wxTextDataObject(all));
			wxTheClipboard->Close();
		}
	} else if (id == ID_TOGGLE_MARK) {
		if (marks_.count(e.seq)) marks_.erase(e.seq);
		else marks_.insert(e.seq);
		rowList_->Refresh();
	} else if (id == ID_ONLY_LEVEL) {
		hiddenLevels_.clear();
		for (char lv : kFilterLevels) {
			if (lv != e.level) hiddenLevels_.insert(lv);
		}
		for (auto& [lv, chk] : levelChecks_) {
			if (chk) chk->SetValue(lv == e.level);
		}
		rebuildShown(false);
	} else if (id == ID_HIDE_LEVEL) {
		hiddenLevels_.insert(e.level);
		for (auto& [lv, chk] : levelChecks_) {
			if (chk && lv == e.level) chk->SetValue(false);
		}
		rebuildShown(false);
	} else if (id == ID_SHOW_ALL_LEVELS) {
		hiddenLevels_.clear();
		for (auto& [lv, chk] : levelChecks_) {
			if (chk) chk->SetValue(true);
		}
		rebuildShown(false);
	} else if (id == ID_EXPORT_SHOWN) {
		exportLines(true);
	} else if (id == ID_EXPORT_ALL) {
		exportLines(false);
	} else if (id == ID_CLEAR_LOGS) {
		clearLogs();
	}
}
