/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LGPL-3.0-or-later
 * This file is part of Template App - see COPYING and COPYING.LESSER.
 */

#pragma once

#include <wx/frame.h>
#include <wx/string.h>

#include <cstdint>
#include <deque>
#include <set>
#include <string>
#include <vector>

class LogRowList;
class wxButton;
class wxCheckBox;
class wxChoice;
class wxSearchCtrl;
class wxSplitterWindow;
class wxStaticText;
class wxTextCtrl;

/*!
 * \file LogViewerFrame.h
 * \brief Separate session-persistent log viewer window modeled after Reactor Control's LogViewer.
 */
class LogViewerFrame : public wxFrame {
public:
	struct Entry {
		uint64_t seq = 0;
		char level = 'I';
		wxString timeText;
		wxString message;
		wxString rawLine;
	};

	LogViewerFrame(wxWindow* parent, const wxString& title);

	void addLines(const std::vector<std::string>& rawLines);
	void clearLogs();
	void syncLevelChoice();
	void refreshThemeColours();

	size_t shownCount() const { return shown_.size(); }
	const Entry& entryAtRow(size_t row) const;
	bool isMarked(uint64_t seq) const { return marks_.count(seq) != 0; }
	const wxString& searchText() const { return search_; }
	static wxString levelTitle(char lv);

private:
	static constexpr size_t kMaxEntries = 20000;

	std::deque<Entry> items_;
	std::vector<Entry> queuedWhilePaused_;
	std::vector<size_t> shown_;
	std::set<uint64_t> marks_;
	std::set<char> hiddenLevels_;
	uint64_t nextSeq_ = 1;
	bool paused_ = false;
	bool onlyMatching_ = false;
	wxString search_;

	wxSearchCtrl* searchBox_ = nullptr;
	wxCheckBox* onlyMatchingChk_ = nullptr;
	std::vector<std::pair<char, wxCheckBox*>> levelChecks_;
	wxChoice* levelChoice_ = nullptr;
	wxButton* pauseBtn_ = nullptr;
	wxSplitterWindow* splitter_ = nullptr;
	LogRowList* rowList_ = nullptr;
	wxTextCtrl* detailCtrl_ = nullptr;
	wxStaticText* statusLbl_ = nullptr;

	static Entry parseLine(uint64_t seq, const std::string& raw);
	bool passesFilter(const Entry& e) const;
	void rebuildShown(bool scrollToBottom);
	void updateStatus();
	void setPaused(bool pause);
	void exportLines(bool onlyShown);
	void showRowMenu(size_t row, const wxPoint& pos);
};
