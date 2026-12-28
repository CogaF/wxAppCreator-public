/*
 * Copyright (C) 2026 Fation Coga. All rights reserved.
 * This file is part of Peltier Controller - licensed software; the source code is not distributed (see LICENSE.txt).
 */

/*!
 * \file TrendChart.h
 * \brief A live chart of values over time, made from the statistics chart of SQLite DB Tools (LedgerVault,
 * same author): its scale and legend that stay in view, "nice" ticks, palette, read-out under the mouse and
 * "nothing cut off" rule, with the parts for categories replaced by those of a time trace:
 *  - several traces, each on the left or the right axis (temperature left, PWM % right), solid, dashed or as
 *    steps (a setpoint), hidden / shown from the legend, the last value written in the legend;
 *  - a band (Tmin ... Tmax), vertical markers ("ramp start"), two cursors A / B with the differences;
 *  - live follow (the last N seconds), wheel zoom of time (over the plot) or of an axis (over it, or with
 *    Shift), drag to pan, double click to see everything again;
 *  - thousands of points drawn as min / max per pixel column; PNG and CSV export.
 * It follows the theme (UiKit::pal()). Time is in seconds from an origin the caller chooses.
 */

#pragma once

#include <functional>
#include <limits>
#include <string>
#include <vector>

#include <wx/panel.h>

class TrendChart : public wxPanel {
public:
	/*! \brief One trace. */
	struct Series {
		wxString name;
		wxString unit;         /*!< "°C", "%" */
		wxColour colour;
		int axis = 0;          /*!< 0 left, 1 right */
		bool dashed = false;
		bool steps = false;    /*!< drawn as steps (a value that holds until the next one) */
		bool visible = true;
		int decimals = 2;
		std::vector<double> t, v;
	};
	/*! \brief A vertical line at a time, with a label. */
	struct Marker {
		double t = 0;
		wxString label;
		wxColour colour;
	};

	explicit TrendChart(wxWindow* parent);

	/*! \brief Adds a trace; returns its index. A colour not given (wxNullColour) comes from the palette. */
	int addSeries(const wxString& name, const wxString& unit, wxColour colour = wxNullColour, int axis = 0, bool dashed = false, bool steps = false,
		int decimals = 2);
	/*! \brief Adds a point (t ascending). Refreshes at most every 100 ms. */
	void add(int series, double t, double v);
	/*! \brief Replaces a trace's points (a target curve drawn ahead). */
	void setPoints(int series, const std::vector<double>& t, const std::vector<double>& v);
	/*! \brief Empties every trace (keeps them), the markers and the cursors. */
	void clearData();
	void setVisible(int series, bool on);
	const std::vector<Series>& series() const { return series_; }

	/*! \brief Shaded band between lo and hi on the left axis (NaN = none). */
	void setBand(double lo, double hi);
	void addMarker(double t, const wxString& label, wxColour colour = wxNullColour);

	/*! \brief Axis titles. */
	void setAxisTitle(int axis, const wxString& title);
	/*! \brief A fixed range for an axis (lo >= hi = automatic). */
	void setAxisRange(int axis, double lo, double hi);
	/*! \brief Live follow: the view shows the last `seconds` (0 = everything) and moves with new points. */
	void setFollow(bool on, double seconds = 300);
	bool following() const { return follow_; }
	/*! \brief Shows everything (and follows again). */
	void fitAll();

	/*! \brief The cursors (NaN = not set). */
	double cursorA() const { return cursorA_; }
	double cursorB() const { return cursorB_; }
	/*! \brief Called when a cursor changes (to show the differences elsewhere). */
	std::function<void()> onCursors;

	/*! \brief CSV: time and one column per trace (the value at that time, empty where a trace has none). */
	bool exportCsv(const wxString& path) const;
	/*! \brief The chart as it is drawn, at its size. */
	bool exportPng(const wxString& path);

	/*! \brief "Nice" marks from lo to hi (about count of them; steps 1, 2 or 5 x 10^n). */
	static std::vector<double> niceTicks(double lo, double hi, int count = 6);
	/*! \brief "12.5 s", "4 min 10 s", "1 h 02 min" for a time axis. */
	static wxString timeText(double seconds);
	/*! \brief The value of a trace at time t (linear between points, held for steps); NaN outside. */
	static double valueAt(const Series& s, double t);

private:
	struct View { double t0 = 0, t1 = 60; double lo[2] = { 0, 0 }, hi[2] = { 1, 1 }; };
	wxRect plotRect() const;
	void updateView();
	double dataT0() const;
	double dataT1() const;
	void autoRange(int axis, double t0, double t1, double& lo, double& hi) const;
	double toX(double t) const;
	double toY(int axis, double v) const;
	double fromX(int x) const;
	double fromY(int axis, int y) const;
	void paint(wxDC& dc);
	void paintSeries(wxDC& dc, const Series& s, const wxRect& r);
	void paintLegend(wxDC& dc);
	void paintCursorBox(wxDC& dc, const wxRect& r);
	void onMenu(const wxPoint& at);
	int legendHit(const wxPoint& p) const;

	std::vector<Series> series_;
	std::vector<Marker> markers_;
	std::vector<wxRect> legendRects_;
	wxString axisTitle_[2];
	bool fixed_[2] = { false, false };
	double fixedLo_[2] = { 0, 0 }, fixedHi_[2] = { 1, 1 };
	double bandLo_ = std::numeric_limits<double>::quiet_NaN(), bandHi_ = std::numeric_limits<double>::quiet_NaN();
	View view_;
	bool follow_ = true;
	double followSpan_ = 300;
	bool userY_[2] = { false, false };   /*!< the user zoomed / panned an axis: no automatic range for it */
	double cursorA_ = std::numeric_limits<double>::quiet_NaN(), cursorB_ = std::numeric_limits<double>::quiet_NaN();
	wxPoint mouse_ { -1, -1 };
	bool dragging_ = false;
	wxPoint dragFrom_;
	View dragView_;
	long long lastRefresh_ = 0;
	bool refreshPending_ = false;
};
