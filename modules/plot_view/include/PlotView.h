/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of LedgerVault (private source; the program's license: LICENSE.md).
 */

#pragma once

#include <wx/bitmap.h>
#include <wx/window.h>

#include <functional>
#include <utility>
#include <vector>

class wxDC;
class wxGraphicsContext;

/*!
 * \file PlotView.h
 * \brief A plot of series over time (the trend of each crypto, the totals of a report): dates on the bottom axis, the unit of the
 * first series on the left axis, the other units together on the right one. Mouse: the wheel zooms the time at the cursor
 * (Ctrl+wheel the left axis, Shift+wheel moves the time), a drag moves the view, a double click shows everything again; the
 * cursor shows a crosshair and the value of each series at its date; a click on a series in the legend hides it or shows it
 * again. Long series are drawn with one lowest / highest pair per column of pixels. The plot is kept in a bitmap: the
 * crosshair never redraws the data.
 */
class PlotView : public wxWindow {
public:
	struct Line {
		wxString name;
		wxString unit;
		wxColour colour;
		bool shown = true;
		std::vector<std::pair<double, double>> points;   //!< (UNIX seconds, value), oldest first
	};

	explicit PlotView(wxWindow* parent);

	void setLines(std::vector<Line> lines);
	const std::vector<Line>& lines() const { return lines_; }
	void setShown(size_t line, bool shown);
	/*! \brief Every shown point in view (the axes follow the data). */
	void fit();
	/*! \brief A series shown or hidden from the legend. */
	std::function<void(size_t line, bool shown)> onShownChanged;

	/*! \brief A distinct colour for the n-th series (a fixed palette, readable on light and dark). */
	static wxColour colourFor(size_t n);

private:
	struct Range { double lo = 0, hi = 1; };

	std::vector<Line> lines_;
	Range x_, left_, right_;
	bool autoX_ = true, autoLeft_ = true, autoRight_ = true;
	wxString leftUnit_, rightUnit_;
	wxRect plot_;
	std::vector<std::pair<wxRect, size_t>> legendHits_;
	wxBitmap cache_;
	bool cacheValid_ = false;
	wxPoint mouse_{ -1, -1 };
	bool dragging_ = false;
	wxPoint dragStart_;
	Range dragX_, dragLeft_, dragRight_;

	bool onRight(const Line& l) const { return !leftUnit_.empty() && l.unit != leftUnit_; }
	void computeRanges();
	void render(wxDC& dc);
	void overlay(wxDC& dc);
	void invalidate() { cacheValid_ = false; Refresh(false); }
	double toX(double t) const { return plot_.x + (t - x_.lo) / (x_.hi - x_.lo) * plot_.width; }
	double fromX(double px) const { return x_.lo + (px - plot_.x) / std::max(1, plot_.width) * (x_.hi - x_.lo); }
	double toY(double v, const Range& r) const { return plot_.y + plot_.height * (1.0 - (v - r.lo) / (r.hi - r.lo)); }
	double fromY(double py, const Range& r) const { return r.lo + (1.0 - (py - plot_.y) / std::max(1, plot_.height)) * (r.hi - r.lo); }

	void onPaint(wxPaintEvent&);
	void onSize(wxSizeEvent&);
	void onMotion(wxMouseEvent&);
	void onLeave(wxMouseEvent&);
	void onWheel(wxMouseEvent&);
	void onDown(wxMouseEvent&);
	void onUp(wxMouseEvent&);
	void onDouble(wxMouseEvent&);
};
