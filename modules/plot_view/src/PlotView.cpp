/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of LedgerVault (private source; the program's license: LICENSE.md).
 */

/*!
 * \file PlotView.cpp
 * \brief Implementation of PlotView.h.
 */

#include "PlotView.h"

#include <wx/dcbuffer.h>
#include <wx/dcgraph.h>
#include <wx/dcmemory.h>
#include <wx/datetime.h>
#include <wx/numformatter.h>
#include <wx/settings.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace {
	constexpr int kLegendWidth = 190;

	/*! \brief A "nice" step (1, 2, 5 x 10^n) that splits span into about count parts. */
	double niceStep(double span, int count) {
		if (span <= 0 || count < 1) return 1;
		const double raw = span / count;
		const double p = std::pow(10.0, std::floor(std::log10(raw)));
		const double f = raw / p;
		return (f < 1.5 ? 1 : f < 3.5 ? 2 : f < 7.5 ? 5 : 10) * p;
	}

	/*! \brief A value as the user reads it: the separators of the language, decimals as the step needs. */
	wxString number(double v, double step) {
		const int decimals = step >= 1 ? 0 : std::min(8, static_cast<int>(std::ceil(-std::log10(step))));
		return wxNumberFormatter::ToString(v, decimals, wxNumberFormatter::Style_WithThousandsSep);
	}

	/*! \brief The steps of the time axis, in seconds (months and years are calendar steps, see timeTicks). */
	struct TimeStep { double seconds; int months; const char* format; };
	const TimeStep kSteps[] = {
		{ 3600, 0, "%d/%m %H:%M" }, { 3 * 3600, 0, "%d/%m %H:%M" }, { 6 * 3600, 0, "%d/%m %H:%M" }, { 12 * 3600, 0, "%d/%m %H:%M" },
		{ 86400, 0, "%d/%m/%Y" }, { 2 * 86400, 0, "%d/%m/%Y" }, { 7 * 86400, 0, "%d/%m/%Y" }, { 14 * 86400, 0, "%d/%m/%Y" },
		{ 0, 1, "%m/%Y" }, { 0, 3, "%m/%Y" }, { 0, 6, "%m/%Y" }, { 0, 12, "%Y" }, { 0, 24, "%Y" }, { 0, 60, "%Y" },
	};

	// wxDateTime::GetTicks() asserts for dates before the Unix epoch; local-midnight alignment (ResetTime) can push a
	// near-epoch value below it. Keep every date fed to wxDateTime at or above this floor so the graph never asserts.
	const double kTimeFloor = 2 * 86400;  // 1970-01-03, clear of any time-zone offset below the epoch
	wxString safeDate(double t, const char* format) {
		if (!(t >= kTimeFloor)) t = kTimeFloor;  // also catches NaN
		return wxDateTime(static_cast<time_t>(t)).Format(format);
	}
	// GetValue() (ms since the epoch) is valid for every date; GetTicks() asserts before 1970, so never use it here.
	double secsOf(const wxDateTime& t) { return t.GetValue().ToDouble() / 1000.0; }

	/*! \brief The dates of the ticks between lo and hi (UNIX seconds, local time), about count of them, and their format. */
	std::vector<double> timeTicks(double lo, double hi, int count, const char*& format) {
		if (!(lo >= kTimeFloor)) lo = kTimeFloor;
		if (!(hi >= lo)) hi = lo;
		const double span = hi - lo;
		const TimeStep* chosen = &kSteps[std::size(kSteps) - 1];
		for (const TimeStep& s : kSteps) {
			const double secs = s.months ? s.months * 30.44 * 86400 : s.seconds;
			if (span / secs <= count) { chosen = &s; break; }
		}
		format = chosen->format;
		std::vector<double> out;
		if (!chosen->months) {
			// Aligned on local midnight / hours.
			wxDateTime t(static_cast<time_t>(lo));
			t.ResetTime();
			double v = secsOf(t);
			while (v < lo) v += chosen->seconds;
			for (; v <= hi && out.size() < 500; v += chosen->seconds) out.push_back(v);
			return out;
		}
		wxDateTime t(static_cast<time_t>(lo));
		t.ResetTime();
		t.SetDay(1);
		if (chosen->months >= 12) t.SetMonth(wxDateTime::Jan);
		while (secsOf(t) < lo) t += wxDateSpan::Months(chosen->months);
		while (secsOf(t) <= hi && out.size() < 500) {
			out.push_back(secsOf(t));
			t += wxDateSpan::Months(chosen->months);
		}
		return out;
	}
}

wxColour PlotView::colourFor(size_t n) {
	static const unsigned char rgb[][3] = { { 31, 119, 180 }, { 255, 127, 14 }, { 44, 160, 44 }, { 214, 39, 40 }, { 148, 103, 189 }, { 140, 86, 75 },
		{ 227, 119, 194 }, { 127, 127, 127 }, { 188, 189, 34 }, { 23, 190, 207 }, { 0, 128, 96 }, { 200, 160, 0 } };
	const auto& c = rgb[n % std::size(rgb)];
	return wxColour(c[0], c[1], c[2]);
}

PlotView::PlotView(wxWindow* parent) : wxWindow(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxFULL_REPAINT_ON_RESIZE | wxWANTS_CHARS) {
	SetBackgroundStyle(wxBG_STYLE_PAINT);
	SetMinSize(FromDIP(wxSize(400, 260)));
	Bind(wxEVT_PAINT, &PlotView::onPaint, this);
	Bind(wxEVT_SIZE, &PlotView::onSize, this);
	Bind(wxEVT_MOTION, &PlotView::onMotion, this);
	Bind(wxEVT_LEAVE_WINDOW, &PlotView::onLeave, this);
	Bind(wxEVT_MOUSEWHEEL, &PlotView::onWheel, this);
	Bind(wxEVT_LEFT_DOWN, &PlotView::onDown, this);
	Bind(wxEVT_LEFT_UP, &PlotView::onUp, this);
	Bind(wxEVT_LEFT_DCLICK, &PlotView::onDouble, this);
}

void PlotView::setLines(std::vector<Line> lines) {
	lines_ = std::move(lines);
	fit();
}

void PlotView::setShown(size_t line, bool shown) {
	if (line >= lines_.size()) return;
	lines_[line].shown = shown;
	if (onShownChanged) onShownChanged(line, shown);
	computeRanges();
	invalidate();
}

void PlotView::fit() {
	autoX_ = autoLeft_ = autoRight_ = true;
	computeRanges();
	invalidate();
}

void PlotView::computeRanges() {
	leftUnit_.clear();
	rightUnit_.clear();
	for (const Line& l : lines_) {
		if (!l.shown || l.points.empty()) continue;
		if (leftUnit_.empty()) leftUnit_ = l.unit;
		else if (l.unit != leftUnit_ && rightUnit_.Find(l.unit) == wxNOT_FOUND) rightUnit_ << (rightUnit_.empty() ? wxString() : wxString(L" \u00B7 ")) << l.unit;
	}
	const double inf = std::numeric_limits<double>::infinity();
	Range x{ inf, -inf }, left{ inf, -inf }, right{ inf, -inf };
	for (const Line& l : lines_) {
		if (!l.shown || l.points.empty()) continue;
		x.lo = std::min(x.lo, l.points.front().first);
		x.hi = std::max(x.hi, l.points.back().first);
	}
	if (x.lo > x.hi) x = { 0, 1 };
	if (x.hi - x.lo < 3600) { x.lo -= 1800; x.hi += 1800; }
	if (autoX_) x_ = x;
	for (const Line& l : lines_) {
		if (!l.shown) continue;
		Range& r = onRight(l) ? right : left;
		for (const auto& [t, v] : l.points) {
			if (t < x_.lo || t > x_.hi) continue;
			r.lo = std::min(r.lo, v);
			r.hi = std::max(r.hi, v);
		}
	}
	auto pad = [](Range r) {
		if (r.lo > r.hi) return Range{ 0, 1 };
		if (r.lo >= 0 && r.lo < (r.hi - r.lo) * 0.5) r.lo = 0;  // values that start near zero: the axis from zero
		const double m = (r.hi - r.lo) * 0.06;
		if (m == 0) return Range{ r.lo - 1, r.hi + 1 };
		return Range{ r.lo == 0 ? 0 : r.lo - m, r.hi + m };
	};
	if (autoLeft_) left_ = pad(left);
	if (autoRight_) right_ = pad(right);
}

void PlotView::onSize(wxSizeEvent& e) {
	invalidate();
	e.Skip();
}

void PlotView::onPaint(wxPaintEvent&) {
	wxAutoBufferedPaintDC dc(this);
	const wxSize size = GetClientSize();
	if (size.x < 10 || size.y < 10) return;
	if (!cacheValid_ || cache_.GetSize() != size) {
		cache_.Create(size);
		wxMemoryDC mem(cache_);
		render(mem);
		cacheValid_ = true;
	}
	dc.DrawBitmap(cache_, 0, 0);
	overlay(dc);
}

void PlotView::render(wxDC& raw) {
	wxGCDC dc(static_cast<wxMemoryDC&>(raw));
	const wxSize size = GetClientSize();
	const wxColour bg = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW);
	const wxColour fg = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT);
	const wxColour grid(fg.Red() / 2 + bg.Red() / 2, fg.Green() / 2 + bg.Green() / 2, fg.Blue() / 2 + bg.Blue() / 2, 70);
	dc.SetBackground(wxBrush(bg));
	dc.Clear();
	dc.SetFont(GetFont());
	dc.SetTextForeground(fg);
	const int textH = dc.GetCharHeight();
	const int legendW = FromDIP(kLegendWidth);
	const int leftW = FromDIP(78), rightW = rightUnit_.empty() ? FromDIP(14) : FromDIP(78);
	plot_ = wxRect(leftW, textH + FromDIP(10), std::max(10, size.x - leftW - rightW - legendW), std::max(10, size.y - textH * 3 - FromDIP(18)));
	// Values: horizontal grid and the left axis; the right one when there is a second unit.
	const double stepL = niceStep(left_.hi - left_.lo, std::max(2, plot_.height / FromDIP(40)));
	dc.SetPen(wxPen(grid, 1));
	for (double v = std::ceil(left_.lo / stepL) * stepL; v <= left_.hi + stepL * 1e-9; v += stepL) {
		const int y = static_cast<int>(toY(v, left_));
		dc.DrawLine(plot_.x, y, plot_.GetRight(), y);
		const wxString t = number(v, stepL);
		dc.DrawText(t, plot_.x - dc.GetTextExtent(t).x - FromDIP(6), y - textH / 2);
	}
	dc.DrawText(leftUnit_, FromDIP(4), FromDIP(2));
	if (!rightUnit_.empty()) {
		const double stepR = niceStep(right_.hi - right_.lo, std::max(2, plot_.height / FromDIP(40)));
		for (double v = std::ceil(right_.lo / stepR) * stepR; v <= right_.hi + stepR * 1e-9; v += stepR) {
			const int y = static_cast<int>(toY(v, right_));
			dc.DrawText(number(v, stepR), plot_.GetRight() + FromDIP(6), y - textH / 2);
		}
		dc.DrawText(rightUnit_, plot_.GetRight() + FromDIP(6), FromDIP(2));
	}
	// Dates: vertical grid and the labels under the plot.
	const char* format = "%d/%m/%Y";
	for (double t : timeTicks(x_.lo, x_.hi, std::max(2, plot_.width / FromDIP(110)), format)) {
		const int x = static_cast<int>(toX(t));
		dc.SetPen(wxPen(grid, 1));
		dc.DrawLine(x, plot_.y, x, plot_.GetBottom());
		const wxString label = safeDate(t, format);
		dc.DrawText(label, x - dc.GetTextExtent(label).x / 2, plot_.GetBottom() + FromDIP(6));
	}
	dc.SetPen(wxPen(fg, 1));
	dc.SetBrush(*wxTRANSPARENT_BRUSH);
	dc.DrawRectangle(plot_);
	// The series, clipped to the plot; long ones as one lowest / highest pair per column of pixels.
	dc.SetClippingRegion(plot_);
	for (const Line& l : lines_) {
		if (!l.shown || l.points.empty()) continue;
		const Range& r = onRight(l) ? right_ : left_;
		dc.SetPen(wxPen(l.colour, FromDIP(2)));
		auto first = std::lower_bound(l.points.begin(), l.points.end(), std::make_pair(x_.lo, -std::numeric_limits<double>::infinity()));
		if (first != l.points.begin()) --first;
		auto last = std::upper_bound(l.points.begin(), l.points.end(), std::make_pair(x_.hi, std::numeric_limits<double>::infinity()));
		if (last != l.points.end()) ++last;
		std::vector<wxPoint> path;
		const bool decimate = std::distance(first, last) > plot_.width * 2;
		int column = std::numeric_limits<int>::min();
		double lo = 0, hi = 0;
		for (auto it = first; it != last; ++it) {
			const int px = static_cast<int>(toX(it->first));
			const double py = toY(it->second, r);
			if (!decimate) { path.emplace_back(px, static_cast<int>(py)); continue; }
			if (px != column) {
				if (column != std::numeric_limits<int>::min()) { path.emplace_back(column, static_cast<int>(lo)); path.emplace_back(column, static_cast<int>(hi)); }
				column = px;
				lo = hi = py;
			} else {
				lo = std::min(lo, py);
				hi = std::max(hi, py);
			}
		}
		if (decimate && column != std::numeric_limits<int>::min()) { path.emplace_back(column, static_cast<int>(lo)); path.emplace_back(column, static_cast<int>(hi)); }
		if (path.size() > 1) dc.DrawLines(static_cast<int>(path.size()), path.data());
		if (!decimate && path.size() <= 400) {  // few points: each one marked
			dc.SetBrush(wxBrush(l.colour));
			for (const wxPoint& p : path) dc.DrawCircle(p, FromDIP(3));
			dc.SetBrush(*wxTRANSPARENT_BRUSH);
		}
	}
	dc.DestroyClippingRegion();
	// The legend: a click hides / shows a series.
	legendHits_.clear();
	int y = plot_.y;
	const int lx = plot_.GetRight() + rightW + FromDIP(8);
	for (size_t i = 0; i < lines_.size(); ++i) {
		const Line& l = lines_[i];
		const wxRect hit(lx, y, legendW - FromDIP(12), textH + FromDIP(4));
		dc.SetPen(wxPen(l.colour, FromDIP(3)));
		const int mid = y + hit.height / 2;
		if (l.shown) dc.DrawLine(lx, mid, lx + FromDIP(18), mid);
		else { dc.SetPen(wxPen(grid, FromDIP(1))); dc.DrawRectangle(lx, mid - FromDIP(4), FromDIP(18), FromDIP(8)); }
		dc.SetTextForeground(l.shown ? fg : grid);
		wxString name = l.name;
		while (name.length() > 3 && dc.GetTextExtent(name).x > hit.width - FromDIP(24)) name = name.Left(name.length() - 2) + wxString(L"\u2026");
		dc.DrawText(name, lx + FromDIP(24), y + FromDIP(2));
		legendHits_.push_back({ hit, i });
		y += hit.height + FromDIP(2);
		if (y > size.y - textH) break;
	}
	dc.SetTextForeground(fg);
}

void PlotView::overlay(wxDC& dc) {
	if (!plot_.Contains(mouse_) || dragging_) return;
	const wxColour fg = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT);
	dc.SetPen(wxPen(fg, 1, wxPENSTYLE_DOT));
	dc.DrawLine(mouse_.x, plot_.y, mouse_.x, plot_.GetBottom());
	dc.DrawLine(plot_.x, mouse_.y, plot_.GetRight(), mouse_.y);
	// The value of each shown series at the date under the cursor (its nearest point).
	const double t = fromX(mouse_.x);
	std::vector<std::pair<wxColour, wxString>> rows;
	rows.push_back({ fg, wxDateTime(static_cast<time_t>(t)).Format("%d/%m/%Y %H:%M") });
	for (const Line& l : lines_) {
		if (!l.shown || l.points.empty()) continue;
		auto it = std::lower_bound(l.points.begin(), l.points.end(), std::make_pair(t, -std::numeric_limits<double>::infinity()));
		if (it == l.points.end() || (it != l.points.begin() && std::abs(std::prev(it)->first - t) < std::abs(it->first - t))) --it;
		const Range& r = onRight(l) ? right_ : left_;
		const double step = niceStep(r.hi - r.lo, 50);
		rows.push_back({ l.colour, l.name + ": " + number(it->second, step) + " " + l.unit + "  (" + wxDateTime(static_cast<time_t>(it->first)).Format("%d/%m/%Y") + ")" });
	}
	dc.SetFont(GetFont());
	int w = 0, h = 0;
	for (const auto& [c, text] : rows) { w = std::max(w, dc.GetTextExtent(text).x); h += dc.GetCharHeight() + 2; }
	int x = mouse_.x + FromDIP(14), y = mouse_.y + FromDIP(14);
	if (x + w + FromDIP(12) > plot_.GetRight()) x = mouse_.x - w - FromDIP(26);
	if (y + h + FromDIP(8) > plot_.GetBottom()) y = std::max(plot_.y, mouse_.y - h - FromDIP(22));
	dc.SetBrush(wxBrush(wxSystemSettings::GetColour(wxSYS_COLOUR_INFOBK)));
	dc.SetPen(wxPen(fg, 1));
	dc.DrawRectangle(x, y, w + FromDIP(12), h + FromDIP(8));
	int ty = y + FromDIP(4);
	for (const auto& [c, text] : rows) {
		dc.SetTextForeground(c == fg ? wxSystemSettings::GetColour(wxSYS_COLOUR_INFOTEXT) : c);
		dc.DrawText(text, x + FromDIP(6), ty);
		ty += dc.GetCharHeight() + 2;
	}
}

void PlotView::onMotion(wxMouseEvent& e) {
	mouse_ = e.GetPosition();
	if (dragging_) {
		const double dx = (mouse_.x - dragStart_.x) / static_cast<double>(std::max(1, plot_.width)) * (dragX_.hi - dragX_.lo);
		const double dyL = (mouse_.y - dragStart_.y) / static_cast<double>(std::max(1, plot_.height)) * (dragLeft_.hi - dragLeft_.lo);
		const double dyR = (mouse_.y - dragStart_.y) / static_cast<double>(std::max(1, plot_.height)) * (dragRight_.hi - dragRight_.lo);
		x_ = { dragX_.lo - dx, dragX_.hi - dx };
		left_ = { dragLeft_.lo + dyL, dragLeft_.hi + dyL };
		right_ = { dragRight_.lo + dyR, dragRight_.hi + dyR };
		autoX_ = autoLeft_ = autoRight_ = false;
		invalidate();
		return;
	}
	bool overLegend = false;
	for (const auto& [rect, i] : legendHits_) overLegend = overLegend || rect.Contains(mouse_);
	SetCursor(overLegend ? wxCursor(wxCURSOR_HAND) : wxNullCursor);
	Refresh(false);  // the crosshair only: the plot comes from the bitmap
}

void PlotView::onLeave(wxMouseEvent&) {
	mouse_ = wxPoint(-1, -1);
	Refresh(false);
}

void PlotView::onWheel(wxMouseEvent& e) {
	if (!plot_.Contains(e.GetPosition()) || e.GetWheelRotation() == 0) return;
	const double factor = e.GetWheelRotation() > 0 ? 1 / 1.25 : 1.25;
	if (e.ShiftDown()) {
		const double d = (x_.hi - x_.lo) * 0.1 * (e.GetWheelRotation() > 0 ? -1 : 1);
		x_ = { x_.lo + d, x_.hi + d };
		autoX_ = false;
	} else if (e.ControlDown()) {
		const double v = fromY(e.GetPosition().y, left_);
		left_ = { v - (v - left_.lo) * factor, v + (left_.hi - v) * factor };
		autoLeft_ = false;
	} else {
		const double t = fromX(e.GetPosition().x);
		x_ = { t - (t - x_.lo) * factor, t + (x_.hi - t) * factor };
		autoX_ = false;
		const bool keepLeft = autoLeft_, keepRight = autoRight_;
		computeRanges();  // the value axes that follow the data fit the time shown
		autoLeft_ = keepLeft;
		autoRight_ = keepRight;
	}
	invalidate();
}

void PlotView::onDown(wxMouseEvent& e) {
	for (const auto& [rect, i] : legendHits_)
		if (rect.Contains(e.GetPosition())) { setShown(i, !lines_[i].shown); return; }
	if (!plot_.Contains(e.GetPosition())) return;
	dragging_ = true;
	dragStart_ = e.GetPosition();
	dragX_ = x_;
	dragLeft_ = left_;
	dragRight_ = right_;
	CaptureMouse();
}

void PlotView::onUp(wxMouseEvent&) {
	if (!dragging_) return;
	dragging_ = false;
	if (HasCapture()) ReleaseMouse();
	Refresh(false);
}

void PlotView::onDouble(wxMouseEvent& e) {
	if (plot_.Contains(e.GetPosition())) fit();
}
