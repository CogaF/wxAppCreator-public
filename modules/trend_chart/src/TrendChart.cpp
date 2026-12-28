/*
 * Copyright (C) 2026 Fation Coga. All rights reserved.
 * This file is part of Peltier Controller - licensed software; the source code is not distributed (see LICENSE.txt).
 */

/*!
 * \file TrendChart.cpp
 * \brief Implementation of TrendChart.h. The ticks, the palette and the "scale and legend stay in view" drawing
 * come from the statistics chart of SQLite DB Tools (LedgerVault).
 */

#include "TrendChart.h"
#include "I18n.h"
#include "Trace.h"
#include "UiKit.h"
#include "UVT.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>

#include <wx/dcbuffer.h>
#include <wx/dcmemory.h>
#include <wx/filedlg.h>
#include <wx/menu.h>
#include <wx/numformatter.h>
#include <wx/time.h>

namespace {
	constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

	// The palette of the statistics chart: strong colours far from each other.
	wxColour paletteColour(size_t i) {
		static const wxColour c[] = { wxColour(31, 95, 175), wxColour(230, 120, 30), wxColour(20, 160, 70), wxColour(200, 60, 120),
			wxColour(128, 90, 200), wxColour(0, 160, 170), wxColour(245, 184, 0), wxColour(120, 120, 120), wxColour(150, 80, 0), wxColour(110, 160, 230) };
		return c[i % (sizeof c / sizeof c[0])];
	}
	// Colours of the palette made lighter on a dark theme (a dark blue line on a dark background cannot be read).
	wxColour onTheme(const wxColour& c) { return UiKit::isDark() ? UiKit::mix(c, *wxWHITE, 0.25) : c; }

	int tickDecimals(const std::vector<double>& ticks) {
		const double step = ticks.size() > 1 ? ticks[1] - ticks[0] : 1;
		return step >= 1 ? 0 : std::min(6, static_cast<int>(std::ceil(-std::log10(step) - 1e-9)));
	}
	// Time marks on steps a clock reads well (10 s, 30 s, 1 min, 5 min, 1 h...); below a second the usual ones.
	std::vector<double> timeTicks(double t0, double t1, int count) {
		static const double steps[] = { 1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 900, 1800, 3600, 7200, 10800, 21600, 43200, 86400 };
		const double raw = (t1 - t0) / std::max(1, count);
		if (raw < 1) return TrendChart::niceTicks(t0, t1, count);
		double step = steps[sizeof steps / sizeof steps[0] - 1];
		for (double s : steps) if (s >= raw) { step = s; break; }
		std::vector<double> out;
		for (double k = std::ceil(t0 / step - 1e-9); out.size() < 200 && k * step <= t1 + 1e-9; ++k) out.push_back(k * step);
		return out;
	}
	wxString number(double v, int decimals) { return wxNumberFormatter::ToString(v, std::clamp(decimals, 0, 6)); }
}

// ---------------------------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------------------------
std::vector<double> TrendChart::niceTicks(double lo, double hi, int count) {
	if (!std::isfinite(lo) || !std::isfinite(hi)) lo = hi = 0;
	if (hi - lo <= 0) { hi = lo + 1; lo -= 1; }
	const double raw = (hi - lo) / std::max(1, count);
	const double magnitude = std::pow(10.0, std::floor(std::log10(raw)));
	const double n = raw / magnitude;
	const double step = (n <= 1 ? 1 : n <= 2 ? 2 : n <= 5 ? 5 : 10) * magnitude;
	std::vector<double> out;
	for (double k = std::ceil(lo / step - 1e-9); out.size() < 200; ++k) {
		const double v = k * step;
		if (v > hi + step * 1e-9) break;
		out.push_back(std::abs(v) < step * 1e-9 ? 0.0 : v);
	}
	return out;
}

wxString TrendChart::timeText(double s) {
	const bool neg = s < 0;
	s = std::abs(s);
	wxString t;
	if (s < 60) t = wxString::Format(s < 10 && std::fmod(s, 1.0) != 0 ? "%.1f s" : "%.0f s", s);
	else if (s < 3600) t = std::fmod(s, 60) < 0.5 ? wxString::Format("%d min", static_cast<int>(s / 60))
		: wxString::Format("%d min %02d s", static_cast<int>(s / 60), static_cast<int>(std::fmod(s, 60)));
	else t = wxString::Format("%d h %02d min", static_cast<int>(s / 3600), static_cast<int>(std::fmod(s, 3600) / 60));
	return neg ? "-" + t : t;
}

double TrendChart::valueAt(const Series& s, double t) {
	if (s.t.empty() || t < s.t.front() || t > s.t.back()) return kNaN;
	const auto it = std::lower_bound(s.t.begin(), s.t.end(), t);
	const size_t i = static_cast<size_t>(it - s.t.begin());
	if (i < s.t.size() && s.t[i] == t) return s.v[i];
	if (i == 0) return s.v.front();
	if (s.steps || i >= s.t.size()) return s.v[i - 1];
	const double f = (t - s.t[i - 1]) / (s.t[i] - s.t[i - 1]);
	return s.v[i - 1] + f * (s.v[i] - s.v[i - 1]);
}

// ---------------------------------------------------------------------------------------------
// Data
// ---------------------------------------------------------------------------------------------
TrendChart::TrendChart(wxWindow* parent) : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxFULL_REPAINT_ON_RESIZE | wxWANTS_CHARS) {
	SetBackgroundStyle(wxBG_STYLE_PAINT);
	SetMinSize(FromDIP(wxSize(320, 200)));
	Bind(wxEVT_PAINT, [this](wxPaintEvent&) { wxAutoBufferedPaintDC dc(this); paint(dc); });
	Bind(wxEVT_MOTION, [this](wxMouseEvent& e) {
		mouse_ = e.GetPosition();
		if (dragging_) {
			const wxRect r = plotRect();
			const double dt = (dragView_.t1 - dragView_.t0) * (mouse_.x - dragFrom_.x) / std::max(1, r.width);
			view_.t0 = dragView_.t0 - dt;
			view_.t1 = dragView_.t1 - dt;
			for (int a = 0; a < 2; ++a) {
				const double dv = (dragView_.hi[a] - dragView_.lo[a]) * (mouse_.y - dragFrom_.y) / std::max(1, r.height);
				view_.lo[a] = dragView_.lo[a] + dv;
				view_.hi[a] = dragView_.hi[a] + dv;
				userY_[a] = true;
			}
			follow_ = false;
		}
		Refresh();
	});
	Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent&) { mouse_ = wxPoint(-1, -1); Refresh(); });
	Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent& e) {
		const int hit = legendHit(e.GetPosition());
		if (hit >= 0) { setVisible(hit, !series_[static_cast<size_t>(hit)].visible); return; }
		if (!plotRect().Contains(e.GetPosition())) return;
		dragging_ = true;
		dragFrom_ = e.GetPosition();
		dragView_ = view_;
		CaptureMouse();
	});
	Bind(wxEVT_LEFT_UP, [this](wxMouseEvent&) { if (dragging_) { dragging_ = false; if (HasCapture()) ReleaseMouse(); } });
	Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent&) { dragging_ = false; });
	Bind(wxEVT_LEFT_DCLICK, [this](wxMouseEvent&) { fitAll(); });
	Bind(wxEVT_RIGHT_UP, [this](wxMouseEvent& e) { onMenu(e.GetPosition()); });
	Bind(wxEVT_MOUSEWHEEL, [this](wxMouseEvent& e) {
		const wxRect r = plotRect();
		const double f = e.GetWheelRotation() > 0 ? 0.8 : 1.25;
		const wxPoint p = e.GetPosition();
		// over an axis (or with Shift): that axis' values; else time, around the mouse
		const int axis = p.x < r.x ? 0 : p.x > r.GetRight() ? 1 : e.ShiftDown() ? 0 : -1;
		if (axis >= 0) {
			const double mid = fromY(axis, std::clamp(p.y, r.y, r.GetBottom()));
			view_.lo[axis] = mid - (mid - view_.lo[axis]) * f;
			view_.hi[axis] = mid + (view_.hi[axis] - mid) * f;
			userY_[axis] = true;
		}
		else {
			const double mid = fromX(std::clamp(p.x, r.x, r.GetRight()));
			view_.t0 = mid - (mid - view_.t0) * f;
			view_.t1 = mid + (view_.t1 - mid) * f;
			follow_ = false;
		}
		Refresh();
	});
	Bind(wxEVT_SIZE, [this](wxSizeEvent& e) { Refresh(); e.Skip(); });
}

int TrendChart::addSeries(const wxString& name, const wxString& unit, wxColour colour, int axis, bool dashed, bool steps, int decimals) {
	Series s;
	s.name = name;
	s.unit = unit;
	s.colour = colour.IsOk() ? colour : paletteColour(series_.size());
	s.axis = std::clamp(axis, 0, 1);
	s.dashed = dashed;
	s.steps = steps;
	s.decimals = decimals;
	series_.push_back(std::move(s));
	return static_cast<int>(series_.size()) - 1;
}

void TrendChart::add(int index, double t, double v) {
	if (index < 0 || index >= static_cast<int>(series_.size())) return;
	Series& s = series_[static_cast<size_t>(index)];
	if (!s.t.empty() && t < s.t.back()) return;   // time only goes forward
	s.t.push_back(t);
	s.v.push_back(v);
	// at most 10 repaints a second, however fast the points come
	const long long now = wxGetLocalTimeMillis().GetValue();
	if (now - lastRefresh_ >= 100) {
		lastRefresh_ = now;
		Refresh();
	}
	else if (!refreshPending_) {
		refreshPending_ = true;
		CallAfter([this] { refreshPending_ = false; lastRefresh_ = wxGetLocalTimeMillis().GetValue(); Refresh(); });
	}
}

void TrendChart::setPoints(int index, const std::vector<double>& t, const std::vector<double>& v) {
	if (index < 0 || index >= static_cast<int>(series_.size())) return;
	series_[static_cast<size_t>(index)].t = t;
	series_[static_cast<size_t>(index)].v = v;
	Refresh();
}

void TrendChart::clearData() {
	for (Series& s : series_) { s.t.clear(); s.v.clear(); }
	markers_.clear();
	cursorA_ = cursorB_ = kNaN;
	follow_ = true;
	userY_[0] = userY_[1] = false;
	Refresh();
}

void TrendChart::setVisible(int index, bool on) {
	if (index < 0 || index >= static_cast<int>(series_.size())) return;
	series_[static_cast<size_t>(index)].visible = on;
	Refresh();
}

void TrendChart::setBand(double lo, double hi) { bandLo_ = lo; bandHi_ = hi; Refresh(); }

void TrendChart::addMarker(double t, const wxString& label, wxColour colour) {
	markers_.push_back({ t, label, colour.IsOk() ? colour : UiKit::pal().info });
	Refresh();
}

void TrendChart::setAxisTitle(int axis, const wxString& title) { axisTitle_[std::clamp(axis, 0, 1)] = title; Refresh(); }

void TrendChart::setAxisRange(int axis, double lo, double hi) {
	axis = std::clamp(axis, 0, 1);
	fixed_[axis] = lo < hi;
	fixedLo_[axis] = lo;
	fixedHi_[axis] = hi;
	userY_[axis] = false;
	Refresh();
}

void TrendChart::setFollow(bool on, double seconds) {
	follow_ = on;
	followSpan_ = std::max(0.0, seconds);
	Refresh();
}

void TrendChart::fitAll() {
	follow_ = true;
	followSpan_ = 0;
	userY_[0] = userY_[1] = false;
	Refresh();
}

double TrendChart::dataT0() const {
	double t = std::numeric_limits<double>::max();
	for (const Series& s : series_) if (!s.t.empty()) t = std::min(t, s.t.front());
	return t == std::numeric_limits<double>::max() ? 0 : t;
}

double TrendChart::dataT1() const {
	double t = std::numeric_limits<double>::lowest();
	for (const Series& s : series_) if (!s.t.empty()) t = std::max(t, s.t.back());
	return t == std::numeric_limits<double>::lowest() ? 60 : t;
}

void TrendChart::autoRange(int axis, double t0, double t1, double& lo, double& hi) const {
	lo = std::numeric_limits<double>::max();
	hi = std::numeric_limits<double>::lowest();
	for (const Series& s : series_) {
		if (!s.visible || s.axis != axis || s.t.empty()) continue;
		auto a = std::lower_bound(s.t.begin(), s.t.end(), t0);
		if (a != s.t.begin()) --a;   // the point before the view: a step reaching into it
		const auto b = std::upper_bound(s.t.begin(), s.t.end(), t1);
		for (auto it = a; it != b && it != s.t.end(); ++it) {
			const double v = s.v[static_cast<size_t>(it - s.t.begin())];
			if (!std::isfinite(v)) continue;
			lo = std::min(lo, v);
			hi = std::max(hi, v);
		}
	}
	if (axis == 0 && std::isfinite(bandLo_) && std::isfinite(bandHi_) && lo <= hi) {   // the band only when it is near the data
		if (bandLo_ > lo - (hi - lo + 1) * 2) lo = std::min(lo, bandLo_);
		if (bandHi_ < hi + (hi - lo + 1) * 2) hi = std::max(hi, bandHi_);
	}
	if (lo > hi) { lo = 0; hi = 1; }
	const double pad = std::max((hi - lo) * 0.08, axis == 0 ? 0.05 : 1.0);
	lo -= pad;
	hi += pad;
}

void TrendChart::updateView() {
	if (follow_) {
		view_.t1 = std::max(dataT1(), dataT0() + 1);
		view_.t0 = followSpan_ > 0 ? std::max(dataT0(), view_.t1 - followSpan_) : dataT0();
		if (view_.t1 - view_.t0 < 1) view_.t1 = view_.t0 + 1;
	}
	for (int a = 0; a < 2; ++a) {
		if (fixed_[a] && !userY_[a]) { view_.lo[a] = fixedLo_[a]; view_.hi[a] = fixedHi_[a]; }
		else if (!userY_[a]) autoRange(a, view_.t0, view_.t1, view_.lo[a], view_.hi[a]);
		if (view_.hi[a] - view_.lo[a] < 1e-9) view_.hi[a] = view_.lo[a] + 1;
	}
}

// ---------------------------------------------------------------------------------------------
// Geometry
// ---------------------------------------------------------------------------------------------
wxRect TrendChart::plotRect() const {
	const wxSize c = GetClientSize();
	bool right = false;
	for (const Series& s : series_) if (s.axis == 1 && s.visible) right = true;
	const int left = FromDIP(64), rightW = right ? FromDIP(56) : FromDIP(14);
	const int top = FromDIP(30), bottom = FromDIP(34);
	return wxRect(left, top, std::max(10, c.x - left - rightW), std::max(10, c.y - top - bottom));
}

double TrendChart::toX(double t) const {
	const wxRect r = plotRect();
	return r.x + (t - view_.t0) / (view_.t1 - view_.t0) * r.width;
}
double TrendChart::toY(int a, double v) const {
	const wxRect r = plotRect();
	return r.GetBottom() - (v - view_.lo[a]) / (view_.hi[a] - view_.lo[a]) * r.height;
}
double TrendChart::fromX(int x) const {
	const wxRect r = plotRect();
	return view_.t0 + (x - r.x) * (view_.t1 - view_.t0) / std::max(1, r.width);
}
double TrendChart::fromY(int a, int y) const {
	const wxRect r = plotRect();
	return view_.lo[a] + (r.GetBottom() - y) * (view_.hi[a] - view_.lo[a]) / std::max(1, r.height);
}

int TrendChart::legendHit(const wxPoint& p) const {
	for (size_t i = 0; i < legendRects_.size(); ++i) if (legendRects_[i].Contains(p)) return static_cast<int>(i);
	return -1;
}

// ---------------------------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------------------------
void TrendChart::paint(wxDC& dc) {
	updateView();
	const UiKit::Palette& p = UiKit::pal();
	const wxColour back = p.surf2, ink = p.ink, grid = UiKit::mix(p.line, back, 0.3);
	dc.SetBackground(wxBrush(back));
	dc.Clear();
	dc.SetFont(GetFont());
	dc.SetTextForeground(ink);
	const wxRect r = plotRect();

	// band, grid, markers
	if (std::isfinite(bandLo_) && std::isfinite(bandHi_)) {
		const int y0 = static_cast<int>(std::clamp(toY(0, bandHi_), double(r.y), double(r.GetBottom())));
		const int y1 = static_cast<int>(std::clamp(toY(0, bandLo_), double(r.y), double(r.GetBottom())));
		dc.SetPen(*wxTRANSPARENT_PEN);
		dc.SetBrush(wxBrush(UiKit::mix(back, p.ok, 0.12)));
		if (y1 > y0) dc.DrawRectangle(r.x, y0, r.width, y1 - y0);
	}
	const std::vector<double> yt = niceTicks(view_.lo[0], view_.hi[0], std::max(3, r.height / FromDIP(40)));
	const std::vector<double> xt = timeTicks(view_.t0, view_.t1, std::max(3, r.width / FromDIP(90)));
	dc.SetPen(wxPen(grid, 1, wxPENSTYLE_DOT));
	for (double v : yt) { const int y = static_cast<int>(toY(0, v)); if (y >= r.y && y <= r.GetBottom()) dc.DrawLine(r.x, y, r.GetRight(), y); }
	for (double t : xt) { const int x = static_cast<int>(toX(t)); if (x >= r.x && x <= r.GetRight()) dc.DrawLine(x, r.y, x, r.GetBottom()); }
	dc.SetPen(wxPen(p.line));
	dc.SetBrush(*wxTRANSPARENT_BRUSH);
	dc.DrawRectangle(r);
	dc.SetClippingRegion(r);
	std::vector<int> rowEnd;   // labels close together go on the next line down
	for (const Marker& m : markers_) {
		const int x = static_cast<int>(toX(m.t));
		if (x < r.x || x > r.GetRight()) continue;
		dc.SetPen(wxPen(m.colour, 1, wxPENSTYLE_SHORT_DASH));
		dc.DrawLine(x, r.y, x, r.GetBottom());
		dc.SetTextForeground(m.colour);
		size_t row = 0;
		while (row < rowEnd.size() && rowEnd[row] > x) ++row;
		if (row == rowEnd.size()) rowEnd.push_back(0);
		rowEnd[row] = x + FromDIP(6) + dc.GetTextExtent(m.label).x;
		dc.DrawText(m.label, x + FromDIP(3), r.y + FromDIP(2) + static_cast<int>(row % 4) * dc.GetCharHeight());
	}
	for (const Series& s : series_) if (s.visible) paintSeries(dc, s, r);
	// cursors
	for (int c = 0; c < 2; ++c) {
		const double t = c == 0 ? cursorA_ : cursorB_;
		if (!std::isfinite(t)) continue;
		const int x = static_cast<int>(toX(t));
		dc.SetPen(wxPen(p.warn, FromDIP(1)));
		dc.DrawLine(x, r.y, x, r.GetBottom());
		dc.SetTextForeground(p.warn);
		dc.DrawText(c == 0 ? "A" : "B", x + FromDIP(3), r.GetBottom() - dc.GetCharHeight() - FromDIP(2));
	}
	dc.DestroyClippingRegion();

	// scales: they stay at the sides of the plot whatever the view shows
	dc.SetTextForeground(ink);
	const int ld = tickDecimals(yt);
	for (double v : yt) {
		const int y = static_cast<int>(toY(0, v));
		if (y < r.y - 1 || y > r.GetBottom() + 1) continue;
		const wxString s = number(v, ld);
		const wxSize e = dc.GetTextExtent(s);
		dc.DrawText(s, r.x - e.x - FromDIP(6), y - e.y / 2);
	}
	bool right = false;
	for (const Series& s : series_) if (s.axis == 1 && s.visible) right = true;
	if (right) {
		const std::vector<double> rt = niceTicks(view_.lo[1], view_.hi[1], std::max(3, r.height / FromDIP(40)));
		const int rd = tickDecimals(rt);
		for (double v : rt) {
			const int y = static_cast<int>(toY(1, v));
			if (y < r.y - 1 || y > r.GetBottom() + 1) continue;
			dc.DrawText(number(v, rd), r.GetRight() + FromDIP(6), y - dc.GetCharHeight() / 2);
		}
	}
	for (double t : xt) {
		const int x = static_cast<int>(toX(t));
		if (x < r.x || x > r.GetRight()) continue;
		const wxString s = timeText(t);
		dc.DrawText(s, x - dc.GetTextExtent(s).x / 2, r.GetBottom() + FromDIP(4));
	}
	dc.SetTextForeground(p.muted);
	if (!axisTitle_[0].empty()) dc.DrawRotatedText(axisTitle_[0], FromDIP(4), r.y + r.height / 2 + dc.GetTextExtent(axisTitle_[0]).x / 2, 90);
	if (right && !axisTitle_[1].empty()) dc.DrawRotatedText(axisTitle_[1], GetClientSize().x - dc.GetCharHeight() - FromDIP(2),
		r.y + r.height / 2 + dc.GetTextExtent(axisTitle_[1]).x / 2, 90);

	paintLegend(dc);
	if (series_.empty() || std::all_of(series_.begin(), series_.end(), [](const Series& s) { return s.t.empty(); })) {
		dc.SetTextForeground(p.muted);
		const wxString e = tr("No data yet.");
		dc.DrawText(e, r.x + (r.width - dc.GetTextExtent(e).x) / 2, r.y + r.height / 2);
	}
	paintCursorBox(dc, r);
}

void TrendChart::paintSeries(wxDC& dc, const Series& s, const wxRect& r) {
	if (s.t.empty()) return;
	const wxColour c = onTheme(s.colour);
	dc.SetPen(wxPen(c, FromDIP(2), s.dashed ? wxPENSTYLE_LONG_DASH : wxPENSTYLE_SOLID));
	// the points in the view (and one each side), as min / max per pixel column when they are many
	auto a = std::lower_bound(s.t.begin(), s.t.end(), view_.t0);
	if (a != s.t.begin()) --a;
	auto b = std::upper_bound(s.t.begin(), s.t.end(), view_.t1);
	if (b != s.t.end()) ++b;
	const size_t i0 = static_cast<size_t>(a - s.t.begin()), i1 = static_cast<size_t>(b - s.t.begin());
	std::vector<wxPoint> pts;
	pts.reserve(std::min<size_t>(i1 - i0, static_cast<size_t>(r.width) * 4 + 8));
	const bool dense = (i1 - i0) > static_cast<size_t>(r.width) * 2;
	int col = INT_MIN;
	double mn = 0, mx = 0, first = 0, last = 0;
	auto flushCol = [&] {
		if (col == INT_MIN) return;
		pts.emplace_back(col, static_cast<int>(toY(s.axis, first)));
		if (mx != mn) {
			pts.emplace_back(col, static_cast<int>(toY(s.axis, mx)));
			pts.emplace_back(col, static_cast<int>(toY(s.axis, mn)));
		}
		pts.emplace_back(col, static_cast<int>(toY(s.axis, last)));
	};
	auto draw = [&] { if (pts.size() > 1) dc.DrawLines(static_cast<int>(pts.size()), pts.data()); else if (pts.size() == 1) dc.DrawCircle(pts[0], FromDIP(2)); pts.clear(); };
	for (size_t i = i0; i < i1; ++i) {
		const double v = s.v[i];
		if (!std::isfinite(v)) { flushCol(); col = INT_MIN; draw(); continue; }   // a gap
		const int x = static_cast<int>(toX(s.t[i]));
		if (dense) {
			if (x != col) { flushCol(); col = x; mn = mx = first = last = v; }
			else { mn = std::min(mn, v); mx = std::max(mx, v); last = v; }
			continue;
		}
		const int y = static_cast<int>(toY(s.axis, v));
		if (s.steps && !pts.empty()) pts.emplace_back(x, pts.back().y);
		pts.emplace_back(x, y);
	}
	flushCol();
	if (s.steps && !pts.empty() && s.t.back() < view_.t1 && i1 == s.t.size()) pts.emplace_back(r.GetRight(), pts.back().y);   // holds until now
	draw();
	(void)r;
}

void TrendChart::paintLegend(wxDC& dc) {
	const UiKit::Palette& p = UiKit::pal();
	legendRects_.assign(series_.size(), wxRect());
	int x = FromDIP(8);
	const int y = FromDIP(6);
	for (size_t i = 0; i < series_.size(); ++i) {
		const Series& s = series_[i];
		if (s.t.empty()) continue;   // a trace not used (yet)
		wxString text = s.name;
		if (!s.v.empty() && std::isfinite(s.v.back())) text << "  " << number(s.v.back(), s.decimals) << (s.unit.empty() ? "" : " ") << s.unit;
		const wxSize e = dc.GetTextExtent(text);
		const wxRect box(x, y, e.x + FromDIP(20), e.y + FromDIP(2));
		if (box.GetRight() > GetClientSize().x - FromDIP(4) && i > 0) break;   // no room: the rest are in the menu
		dc.SetPen(*wxTRANSPARENT_PEN);
		dc.SetBrush(wxBrush(s.visible ? onTheme(s.colour) : p.off));
		dc.DrawRectangle(x, y + (e.y - FromDIP(10)) / 2 + 1, FromDIP(14), FromDIP(10));
		dc.SetTextForeground(s.visible ? p.ink : p.muted);
		dc.DrawText(text, x + FromDIP(18), y);
		legendRects_[i] = box;
		x = box.GetRight() + FromDIP(14);
	}
}

void TrendChart::paintCursorBox(wxDC& dc, const wxRect& r) {
	if (!r.Contains(mouse_) || dragging_) return;
	const UiKit::Palette& p = UiKit::pal();
	const double t = fromX(mouse_.x);
	dc.SetPen(wxPen(UiKit::mix(p.ink, p.surf2, 0.5), 1, wxPENSTYLE_DOT));
	dc.DrawLine(mouse_.x, r.y, mouse_.x, r.GetBottom());
	std::vector<std::pair<wxString, wxColour>> lines;
	lines.push_back({ timeText(t), p.ink });
	for (const Series& s : series_) {
		if (!s.visible) continue;
		const double v = valueAt(s, t);
		if (!std::isfinite(v)) continue;
		lines.push_back({ s.name + ": " + number(v, s.decimals) + (s.unit.empty() ? "" : " ") + s.unit, onTheme(s.colour) });
	}
	if (std::isfinite(cursorA_) && std::isfinite(cursorB_)) lines.push_back({ wxString::Format(tr("dt: %s"), timeText(cursorB_ - cursorA_)), p.warn });
	int w = 0, h = 0;
	for (const auto& [text, c] : lines) { const wxSize e = dc.GetTextExtent(text); w = std::max(w, e.x); h += e.y; }
	const int pad = FromDIP(6);
	int bx = mouse_.x + FromDIP(14), by = mouse_.y + FromDIP(10);
	if (bx + w + 2 * pad > r.GetRight()) bx = mouse_.x - FromDIP(14) - w - 2 * pad;
	if (by + h + 2 * pad > r.GetBottom()) by = r.GetBottom() - h - 2 * pad;
	dc.SetPen(wxPen(p.surfLine));
	dc.SetBrush(wxBrush(UiKit::mix(p.surf2, p.bg, 0.3)));
	dc.DrawRoundedRectangle(bx, by, w + 2 * pad, h + 2 * pad, FromDIP(4));
	int ly = by + pad;
	for (const auto& [text, c] : lines) {
		dc.SetTextForeground(c);
		dc.DrawText(text, bx + pad, ly);
		ly += dc.GetTextExtent(text).y;
	}
}

// ---------------------------------------------------------------------------------------------
// Menu, export
// ---------------------------------------------------------------------------------------------
void TrendChart::onMenu(const wxPoint& at) {
	enum { kFollow = 1, kFit, kA, kB, kClear, kPng, kCsv, kSeries = 100 };
	wxMenu menu;
	menu.AppendCheckItem(kFollow, tr("Follow latest"))->Check(follow_);
	menu.Append(kFit, tr("Fit all"));
	menu.AppendSeparator();
	const double t = fromX(at.x);
	menu.Append(kA, tr("Set cursor A here"));
	menu.Append(kB, tr("Set cursor B here"));
	menu.Append(kClear, tr("Clear cursors"))->Enable(std::isfinite(cursorA_) || std::isfinite(cursorB_));
	menu.AppendSeparator();
	for (size_t i = 0; i < series_.size(); ++i) menu.AppendCheckItem(kSeries + static_cast<int>(i), series_[i].name)->Check(series_[i].visible);
	menu.AppendSeparator();
	menu.Append(kPng, tr("Export PNG..."));
	menu.Append(kCsv, tr("Export CSV..."));
	const int id = GetPopupMenuSelectionFromUser(menu, at);
	if (id == kFollow) setFollow(!follow_, followSpan_ > 0 ? followSpan_ : 300);
	else if (id == kFit) fitAll();
	else if (id == kA || id == kB) {
		(id == kA ? cursorA_ : cursorB_) = t;
		if (onCursors) onCursors();
		Refresh();
	}
	else if (id == kClear) { cursorA_ = cursorB_ = kNaN; if (onCursors) onCursors(); Refresh(); }
	else if (id >= kSeries && id < kSeries + static_cast<int>(series_.size())) setVisible(id - kSeries, !series_[static_cast<size_t>(id - kSeries)].visible);
	else if (id == kPng || id == kCsv) {
		wxFileDialog dlg(this, id == kPng ? tr("Export PNG...") : tr("Export CSV..."), wxString(), id == kPng ? "chart.png" : "chart.csv",
			id == kPng ? "PNG (*.png)|*.png" : "CSV (*.csv)|*.csv", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
		if (dlg.ShowModal() != wxID_OK) return;
		if (!(id == kPng ? exportPng(dlg.GetPath()) : exportCsv(dlg.GetPath())))
			UiKit::messageBox(tr("Cannot write the file."), tr("Export CSV..."), wxOK | wxICON_ERROR, this);
	}
}

bool TrendChart::exportCsv(const wxString& path) const {
	std::ofstream f(std::filesystem::path(path.ToStdWstring()), std::ios::binary);   // wide: any characters in the path
	if (!f) return false;
	f.precision(10);   // the default 6 digits round the time to 0.1 s after 2.8 h, to 1 s after 28 h
	f << "t_s";
	for (const Series& s : series_) f << "," << '"' << s.name.utf8_string() << (s.unit.empty() ? "" : " [" + s.unit.utf8_string() + "]") << '"';
	f << "\n";
	// every time any trace has a point, the others' values at that time
	std::map<double, bool> times;
	for (const Series& s : series_) for (double t : s.t) times[t] = true;
	for (const auto& [t, unused] : times) {
		f << t;
		for (const Series& s : series_) {
			const auto it = std::lower_bound(s.t.begin(), s.t.end(), t);
			f << ",";
			if (it != s.t.end() && *it == t) f << s.v[static_cast<size_t>(it - s.t.begin())];
		}
		f << "\n";
	}
	return static_cast<bool>(f);
}

bool TrendChart::exportPng(const wxString& path) {
	const wxSize sz = GetClientSize();
	wxBitmap bmp(sz);
	{
		wxMemoryDC dc(bmp);
		const wxPoint m = mouse_;
		mouse_ = wxPoint(-1, -1);   // no read-out box in the picture
		paint(dc);
		mouse_ = m;
	}
	return bmp.SaveFile(path, wxBITMAP_TYPE_PNG);
}
