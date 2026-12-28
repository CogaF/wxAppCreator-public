#pragma once
#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <cmath>
#include "mUtils.h"
#include "MyGraphicDataCollector.h"
#include "LogViewer.h"

//#include "MainWindow.h"

/**
 * @enum PaintStyle
 * @brief Defines how the graph data should be painted.
 */
enum PaintStyle {
    DRAW_POINTS = 0,           ///< Draw small points.
    DRAW_LARGE_POINTS,         ///< Draw medium-sized points.
    DRAW_EXTRA_LARGE_POINTS,   ///< Draw extra-large points.
    DRAW_PATH,                 ///< Draw a continuous path.
};

/**
 * @enum PointStyle
 * @brief Defines the style of points to be drawn.
 */
enum PointStyle {
    POINT_STYLE_CIRCLE = 0, ///< Small circle point.
    BIG_POINT,              ///< Large filled point.
    POINT_STYLE_CROSS,      ///< Cross-style point.
    POINT_STYLE_ELLIPSE,    ///< Ellipse point.
    ADAPTIVE_POINT,         ///< Adaptive point (changes with zoom/scale).
};

/**
 * @class GraphPanel
 * @brief A custom wxPanel for plotting graphs with interactive zooming, dragging,
 *        and hover-based coordinate display.
 */
class GraphPanel : public wxPanel {
public:
    /**
     * @brief Construct a new Graph Panel.
     * @param parent Parent wxWindow.
     * @param thisStatusBar Pointer to the parent status bar (used for hover info).
     * @param data Initial dataset to plot.
     * @param Marings Margins for graph layout.
     * @param legenfOffset Offset for legend placement.
     */
    GraphPanel(wxWindow* parent, wxStatusBar* thisStatusBar,
        std::vector<double> data, wxPoint Marings, int legenfOffset);

    wxWindow* _parent;                ///< Pointer to parent window.
    wxStatusBar* _FromParentStatusBar;///< Pointer to parent status bar.
    wxString xAxisLabel = "x";        ///< Label for X-axis.
    wxString yAxisLabel = "y";        ///< Label for Y-axis.

    LogViewer* mLog = nullptr;                  ///< Pointer to log viewer.

    wxBitmap m_cachedBitmap;          ///< Cached bitmap for double-buffered drawing.
    bool m_bitmapValid = false;       ///< True if cached bitmap is valid.

    PaintStyle thisPaintStyle = DRAW_POINTS; ///< Current paint style.

    bool isDragging = false;          ///< True if user is dragging graph.
    wxPoint dragStart;                ///< Starting point of drag.
    double dragStart_x_min = -10, dragStart_x_max = 10; ///< Saved X-axis range when dragging starts.
    double dragStart_y_min = -10, dragStart_y_max = 10; ///< Saved Y-axis range when dragging starts.

    std::vector<std::function<double(double)>> functions; ///< Functions to plot.
    std::vector<wxColour> functionColors;                 ///< Colors for plotted functions.

    std::vector<wxRealPoint> pointsToDraw;    ///< Points to draw on graph.
    std::vector<PointStyle> pointsStyleToDraw;///< Styles of points to draw.

    std::vector<MyGraphicDataCollector>* _dataCollectors = nullptr; ///< Data collectors to be plotted.

    double this_x_min = -10;   ///< Minimum X-axis value.
    double this_x_max = 10;    ///< Maximum X-axis value.
    double this_y_min = -10;   ///< Minimum Y-axis value.
    double this_y_max = 10;    ///< Maximum Y-axis value.
    double graphQuality = 0.15;///< Quality/resolution factor of graph rendering.
    bool hasPopStatusBar = false; ///< Whether the panel has its own status bar.

    int tickCountX = 10; ///< Number of ticks on X-axis.
    int tickCountY = 10; ///< Number of ticks on Y-axis.

    int _XmarginOffset = 30; ///< Margin for Y-axis values.
    int _YmarginOffset = 30; ///< Margin for X-axis values.
    int _LegendOffset = 50;  ///< Margin for legend.
    int _legendCorrection = 7; ///< Correction offset for legend.

    bool showLogScaleX = false;

    /** @name Drawing API */
    ///@{
    void OnDrawExample();                                   ///< Example function to add a graph.
    void DrawAdaptivePoint(wxRealPoint _wxPt);              ///< Draw an adaptive point on the graph.
    void DrawBigPoint(wxRealPoint _wxPt);                   ///< Draw a bigger point on the graph.
    void DrawCross(wxRealPoint _wxPt);                      ///< Draw a cross-shaped point.
    void DrawCircle(wxRealPoint _wxPt, double radius);      ///< Draw a circle at given point.
    void DrawLine(wxRealPoint _wxPt1, wxRealPoint _wxPt2);  ///< Draw a line segment between two points.
    void DrawText(wxRealPoint _wxPt, wxString text);        ///< Draw text at given location.
    void ClearDrawing();                                    ///< Clear all drawings.
    void DrawGraph(wxPaintDC& dc);                          ///< Draw the graph including axes and data.
    void DisableInteractiveGraph();                         ///< Disable interactive zooming and dragging.
    void EnableInteractiveGraph();                          ///< Enable interactive zooming and dragging.
    void SetColor(wxColour color);                          ///< Set the current drawing color.
	void setRunningGraph(bool runningStatus);		        ///< Set the graph as running dynamic updates
    ///@}

private:
    /**
     * @enum functionCaller
     * @brief Internal enum to track what drawing function is currently active.
     */
    enum functionCaller {
        DrawRefreshDefault_fc = 0, ///< Default refresh.
        DrawAdaptivePoint_fc,      ///< Adaptive point drawing.
        DrawBigPoint_fc,           ///< Big point drawing.
        DrawCross_fc,              ///< Cross drawing.
        DrawCircle_fc,             ///< Circle drawing.
        DrawLine_fc,               ///< Line drawing.
        DrawText_fc,               ///< Text drawing.
        DrawDataFromVectors_fc,    ///< Data drawing from collectors.
        ClearDrawing_fc,           ///< Clear drawing.
    };

	bool isGraphRunning = false;               ///< Whether the graph is currently running (dynamic updates).

    void _setRunningGraph(bool _runningStatus);

    std::vector<wxPoint2DDouble> _pointsToDraw;  ///< Stored points to render.
    std::vector<wxColour> _pointsColorToDraw;   ///< Colors of stored points.
    std::vector<PointStyle> _pointsStyleToDraw; ///< Styles of stored points.
    std::vector<wxString> _legendDescription;   ///< Descriptions for legend.
    std::vector<std::chrono::time_point<std::chrono::system_clock>> _pointsTime; ///< Time info for points.

    /**
     * @brief Read data from collectors and prepare them for rendering.
     * @param myCollectors Data collectors.
     */
    void ReadDataFromCollectors(std::vector<MyGraphicDataCollector> myCollectors);

    /**
     * @brief Decimate a sorted XY dataset to reduce number of points.
     * @param input Input vector of points.
     * @return Reduced vector of points.
     */
    std::vector<wxPoint2DDouble> DecimateSortedXY(const std::vector<wxPoint2DDouble>& input);

    functionCaller mCaller = DrawRefreshDefault_fc; ///< Currently active drawing function.

    bool hasLegend = false; ///< Whether to display legend.

    wxRealPoint* _DrawAdaptivePoint = nullptr; ///< Temp storage for adaptive point drawing.
    wxRealPoint* _DrawBigPoint = nullptr;      ///< Temp storage for big point drawing.
    wxRealPoint* _DrawCross = nullptr;         ///< Temp storage for cross drawing.
    wxRealPoint* _DrawCircle = nullptr;        ///< Temp storage for circle drawing.
    double _CircleRadius = 0.0;            ///< Circle radius for drawing.
    wxRealPoint* _DrawLinePT1 = nullptr;       ///< First point of line.
    wxRealPoint* _DrawLinePT2 = nullptr;       ///< Second point of line.
    wxRealPoint* _DrawTextPt = nullptr;        ///< Position of text.
    wxString _DrawTextStr;           ///< String to draw.
    wxColour _mColor = *wxRED;       ///< Current drawing color.

    const double maxQuality = 950;   ///< Maximum quality value.
    const double minQuality = 20;    ///< Minimum quality value.

    /** @name Event Handlers */
    ///@{
    void OnPaint(wxPaintEvent&);                        ///< Handle paint event.
    void OnHoverTimer(wxTimerEvent& event);             ///< Update status bar during hover.
    void OnMouseMove(wxMouseEvent& event);              ///< Handle mouse movement.
    void OnMouseLeave(wxMouseEvent& event);             ///< Handle mouse leaving panel.
    void OnMouseWheel(wxMouseEvent& event);             ///< Handle zooming in/out with mouse wheel.
    void OnMouseLeftDown(wxMouseEvent& event);          ///< Handle mouse left button down (start drag).
    void OnMouseLeftUP(wxMouseEvent& event);            ///< Handle mouse left button up (stop drag).
    void DrawAxis(wxAutoBufferedPaintDC& DrawContext);  ///< Draw graph axes.
    void rstCaller();                                   ///< Reset function caller state.
    ///@}

    double toScreen_x(double x_val, double x_min, double x_scale, double width);
    double toScreen_y(double y_val, double y_min, double y_scale, double height);

    wxTimer hoverTimer;     ///< Timer for hover updates.
    wxPoint lastMousePos;   ///< Last recorded mouse position.
};
