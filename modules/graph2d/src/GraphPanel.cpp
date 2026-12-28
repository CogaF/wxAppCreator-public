#include "GraphPanel.h"


GraphPanel::GraphPanel(wxWindow* parent, wxStatusBar* parentStatusBar, std::vector<double> data, wxPoint margins, int legenfOffset)
    : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxSize(800, 600)), hoverTimer(this)
{
	
	_XmarginOffset = margins.x;
	_YmarginOffset = margins.y;
    _LegendOffset = legenfOffset;
    _parent = parent;
	_FromParentStatusBar = parentStatusBar;
    //_FromParentStatusBar->SetStatusText("Ready");
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    Bind(wxEVT_PAINT, &GraphPanel::OnPaint, this);
    // Bind the timer event
    Bind(wxEVT_TIMER, &GraphPanel::OnHoverTimer, this); 
	//Bind event for mouse move
    Bind(wxEVT_MOTION, &GraphPanel::OnMouseMove, this);
	//Bind event for mouse leave
    Bind(wxEVT_LEAVE_WINDOW, &GraphPanel::OnMouseLeave, this);
	//Bind event for mouse wheel
    Bind(wxEVT_MOUSEWHEEL, &GraphPanel::OnMouseWheel, this);
    //Start dragging
    Bind(wxEVT_LEFT_DOWN, &GraphPanel::OnMouseLeftDown, this);
    //End dragging
    Bind(wxEVT_LEFT_UP, &GraphPanel::OnMouseLeftUP, this);
    Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent&) { isDragging = false; });
    /*
    // Perform dragging
    Bind(wxEVT_MOTION,&GraphPanel::OnMousePerformDrag, this);
    */
}

void GraphPanel::SetColor(wxColour color) {
    _mColor = color;
}

void GraphPanel::OnMouseWheel(wxMouseEvent& evt) {
    int rotation = evt.GetWheelRotation();
    wxPoint pos = evt.GetPosition(); // mouse position in panel coords
    double factor = 1.25;

    //getting the size of the panel where to draw
    const int w = this->GetSize().GetWidth() - _XmarginOffset - _LegendOffset;
    const int h = this->GetSize().GetHeight() - _YmarginOffset;
    if (w <= 0 || h <= 0 || this_x_max <= this_x_min || this_y_max <= this_y_min) return;

    double scale_x = w / (this_x_max - this_x_min);
    double scale_y = h / (this_y_max - this_y_min);

    // Mouse position in graph coordinates
    double mouse_x = (pos.x - _XmarginOffset /2 - _LegendOffset + _legendCorrection) / scale_x + this_x_min;
    double mouse_y = (h - (pos.y - _YmarginOffset /2)) / scale_y + this_y_min;

    // Zoom in or out?
    double f_in = 1.0 / factor;   // shrink
    double f_out = factor;         // expand

    bool zoomIn = rotation > 0;

    //check keyboard state here
    bool ZoomX = false;
    bool ZoomY = false;

    if(wxGetKeyState(WXK_CONTROL)){
        if (wxGetKeyState(WXK_SHIFT)) {
            ZoomY = true;
        }
        else {
            ZoomX = true;
        }

    }

    // Decide what to zoom
    if (ZoomX) {
        // --- Zoom X only ---
        if (zoomIn) {
            this_x_min = mouse_x - (mouse_x - this_x_min) * f_in;
            this_x_max = mouse_x + (this_x_max - mouse_x) * f_in;
        }
        else {
            this_x_min = mouse_x - (mouse_x - this_x_min) * f_out;
            this_x_max = mouse_x + (this_x_max - mouse_x) * f_out;
        }
    }
    else if (ZoomY) {
        // --- Zoom Y only ---
        if (zoomIn) {
            this_y_min = mouse_y - (mouse_y - this_y_min) * f_in;
            this_y_max = mouse_y + (this_y_max - mouse_y) * f_in;
        }
        else {
            this_y_min = mouse_y - (mouse_y - this_y_min) * f_out;
            this_y_max = mouse_y + (this_y_max - mouse_y) * f_out;
        }
    }
    else {
        // --- Zoom both axes ---
        if (zoomIn) {
            this_x_min = mouse_x - (mouse_x - this_x_min) * f_in;
            this_x_max = mouse_x + (this_x_max - mouse_x) * f_in;
            this_y_min = mouse_y - (mouse_y - this_y_min) * f_in;
            this_y_max = mouse_y + (this_y_max - mouse_y) * f_in;
        }
        else {
            this_x_min = mouse_x - (mouse_x - this_x_min) * f_out;
            this_x_max = mouse_x + (this_x_max - mouse_x) * f_out;
            this_y_min = mouse_y - (mouse_y - this_y_min) * f_out;
            this_y_max = mouse_y + (this_y_max - mouse_y) * f_out;
        }
    }

    this->Refresh(); // redraw with new limits

}

void GraphPanel::OnMouseLeftDown(wxMouseEvent& evt) {
    isDragging = true;
    dragStart = evt.GetPosition();

    // Save current axis limits at drag start
    dragStart_x_min = this_x_min;
    dragStart_x_max = this_x_max;
    dragStart_y_min = this_y_min;
    dragStart_y_max = this_y_max;
        this->CaptureMouse(); // capture mouse until released
}

void GraphPanel::OnMouseLeftUP(wxMouseEvent& evt) {
    if (isDragging) {
        isDragging = false;
        if (this->HasCapture()) this->ReleaseMouse();
    }
}

void GraphPanel::OnMouseMove(wxMouseEvent& event) {
    lastMousePos = event.GetPosition();

    // Hover status bar update
    hoverTimer.Stop();
    hoverTimer.Start(25, wxTIMER_ONE_SHOT);

    // Dragging
    if (isDragging && event.Dragging() && event.LeftIsDown()) {
        wxPoint pos = event.GetPosition();
        int dx = pos.x - dragStart.x;
        int dy = pos.y - dragStart.y;

        //getting the size of the panel where to draw
        const int w = this->GetSize().GetWidth() - _XmarginOffset - _LegendOffset;
        const int h = this->GetSize().GetHeight() - _YmarginOffset;

        double scale_x = w / (dragStart_x_max - dragStart_x_min);
        double scale_y = h / (dragStart_y_max - dragStart_y_min);

        double delta_x = -dx / scale_x;
        double delta_y = dy / scale_y; // y inverted

        this_x_min = dragStart_x_min + delta_x;
        this_x_max = dragStart_x_max + delta_x;
        this_y_min = dragStart_y_min + delta_y;
        this_y_max = dragStart_y_max + delta_y;

        Refresh();
    }
}

void GraphPanel::OnMouseLeave(wxMouseEvent& event) {
    hoverTimer.Stop();
    if (_FromParentStatusBar && hasPopStatusBar) {
        _FromParentStatusBar->PopStatusText(0);
		hasPopStatusBar = false;
    }
    //_FromParentStatusBar->SetStatusText("Ready");
}

void GraphPanel::OnHoverTimer(wxTimerEvent& event) {
    if (!this) return;
    //getting the size of the panel where to draw
    const int w = this->GetSize().GetWidth() - _XmarginOffset - _LegendOffset;
    const int h = this->GetSize().GetHeight() - _YmarginOffset;

    double x_min = this_x_min, x_max = this_x_max;
    double y_min = this_y_min, y_max = this_y_max;

    double scale_x = w / (x_max - x_min);
    double scale_y = h / (y_max - y_min);

    // Inverse mapping: from pixel (screen) → logical coordinates
    double x_val = (lastMousePos.x - _XmarginOffset /2 - _LegendOffset + _legendCorrection) / scale_x + x_min;
    double y_val = (h - (lastMousePos.y - _YmarginOffset /2)) / scale_y + y_min;

    wxString x_val_str = mUtils::adaptNrToStr(x_val);
    wxString y_val_str = mUtils::adaptNrToStr(y_val);
    wxString statusText = "x = " + x_val_str + ", y = " + y_val_str;
                        

	if (_FromParentStatusBar && hasPopStatusBar) {
		_FromParentStatusBar->PopStatusText(0);
		hasPopStatusBar = false;
	}
    if (_FromParentStatusBar) {
        _FromParentStatusBar->PushStatusText(statusText,0);
        hasPopStatusBar = true;
    }
}

void GraphPanel::DrawAdaptivePoint(wxRealPoint _wxPt) {
	pointsStyleToDraw.push_back(ADAPTIVE_POINT);
	pointsToDraw.push_back(_wxPt);
    _DrawAdaptivePoint = new wxRealPoint(_wxPt);
    mCaller = DrawAdaptivePoint_fc;
    this->Refresh();
}

void GraphPanel::DrawBigPoint(wxRealPoint _wxPt) {
	pointsStyleToDraw.push_back(BIG_POINT);
	pointsToDraw.push_back(_wxPt);
    _DrawBigPoint = new wxRealPoint(_wxPt);
    mCaller = DrawBigPoint_fc;
	this->Refresh();
}

void GraphPanel::DrawCross(wxRealPoint _wxPt) {
	pointsStyleToDraw.push_back(POINT_STYLE_CROSS);
	pointsToDraw.push_back(_wxPt);
    _DrawCross = new wxRealPoint(_wxPt);
    mCaller = DrawCross_fc;
	this->Refresh();

}

void GraphPanel::DrawCircle(wxRealPoint _wxPt, double radius) {
	pointsStyleToDraw.push_back(POINT_STYLE_CIRCLE);
	pointsToDraw.push_back(_wxPt);
    _DrawCircle = new wxRealPoint(_wxPt);
    _CircleRadius = radius;
    mCaller = DrawCircle_fc;
	this->Refresh();

}

void GraphPanel::DrawLine(wxRealPoint _wxPt1, wxRealPoint _wxPt2) {
    _DrawLinePT1 = new wxRealPoint(_wxPt1);
    _DrawLinePT2 = new wxRealPoint(_wxPt2);
    mCaller = DrawLine_fc;
	this->Refresh();

}

void GraphPanel::DrawText(wxRealPoint _wxPt, wxString text) {
    _DrawTextPt = new wxRealPoint(_wxPt);
    _DrawTextStr = text;
    mCaller = DrawText_fc;
	this->Refresh();

}

void GraphPanel::ClearDrawing() {
    mCaller = ClearDrawing_fc;
	this->Refresh();

}

void GraphPanel::DrawGraph(wxPaintDC& dc) {

}

void GraphPanel::DisableInteractiveGraph() {
    Unbind(wxEVT_MOUSEWHEEL, &GraphPanel::OnMouseWheel, this);
    Unbind(wxEVT_LEFT_DOWN, &GraphPanel::OnMouseLeftDown, this);
    Unbind(wxEVT_LEFT_UP, &GraphPanel::OnMouseLeftUP, this);
    isDragging = false;


}

void GraphPanel::EnableInteractiveGraph() {
    Bind(wxEVT_MOUSEWHEEL, &GraphPanel::OnMouseWheel, this);
    Bind(wxEVT_LEFT_DOWN, &GraphPanel::OnMouseLeftDown, this);
    Bind(wxEVT_LEFT_UP, &GraphPanel::OnMouseLeftUP, this);
}


void GraphPanel::_setRunningGraph(bool _runningStatus) {

}

void GraphPanel::rstCaller(){
    mCaller = DrawRefreshDefault_fc;
}


std::vector<wxPoint2DDouble> GraphPanel::DecimateSortedXY(const std::vector<wxPoint2DDouble>& input)
{
    std::vector<wxPoint2DDouble> result;
    int decimated = 0;

    if (input.empty()) return result;

    double x_min = this_x_min;
    double x_max = this_x_max;
    double y_min = this_y_min;
    double y_max = this_y_max;

    double vicinityFactor = minQuality + (maxQuality - minQuality) * graphQuality;
    double vicinityX = (x_max - x_min) / vicinityFactor;
    double vicinityY = (y_max - y_min) / vicinityFactor;

    // First point always kept
    result.push_back(input.front());

    for (size_t i = 1; i < input.size(); ++i)
    {
        const auto& pt = input[i];
        const auto& last = result.back();

        // Check if point is outside the vicinity box of the last kept point
        if (std::abs(pt.m_x - last.m_x) > vicinityX || std::abs(pt.m_y - last.m_y) > vicinityY)
        {
            result.push_back(pt); // keep it
        }
        else
        {
            decimated++;
        }
    }

    //mLog->addLog("GraphPanel: Decimated " + std::to_string(decimated) + " points using SortedXY decimation");
    return result;
}

void GraphPanel::setRunningGraph(bool runningStatus) {
    isGraphRunning = runningStatus;
	_setRunningGraph(runningStatus);
}

void GraphPanel::OnPaint(wxPaintEvent&) {
    if (this) {

        wxAutoBufferedPaintDC thisDrawContext(this);
        wxGraphicsContext* thisGraphicContext = wxGraphicsContext::Create(thisDrawContext);
        thisDrawContext.Clear();

        if (!thisGraphicContext) return;

        //getting the size of the panel where to draw
        const int w = this->GetSize().GetWidth() - _XmarginOffset - _LegendOffset;
        const int h = this->GetSize().GetHeight() - _YmarginOffset;
        if (w <= 0 || h <= 0 || this_x_max <= this_x_min || this_y_max <= this_y_min) { delete thisGraphicContext; return; }


        //getting the current axis limits
        double x_min = this_x_min, x_max = this_x_max;
        double y_min = this_y_min, y_max = this_y_max;

        double forCycleIncrement = (this_x_max - this_x_min) / 2500;

        //getting the scale factors for x and y
        double scale_x = w / (x_max - x_min);
        double scale_y = h / (y_max - y_min);
        auto to_screen_x = [&](double x) { return (x - x_min) * scale_x + _XmarginOffset / 2 + _LegendOffset - _legendCorrection; };
        auto to_screen_y = [&](double y) { return (h - (y - y_min) * scale_y) + _YmarginOffset / 2; };


        DrawAxis(thisDrawContext);



        // Legend
        int legend_x = 3;
        int legend_y = 20;

        thisDrawContext.SetFont(wxFont(9, wxFONTFAMILY_SWISS, wxFONTSTYLE_ITALIC, wxFONTWEIGHT_THIN));
        // Blue line for log(x)
        thisDrawContext.SetPen(wxPen(*wxBLACK, 3));
        thisDrawContext.DrawText("Legend", legend_x, legend_y - 7);
        legend_y += 25;


        switch (mCaller) {
        case DrawRefreshDefault_fc:
            if (_dataCollectors != nullptr && _dataCollectors->size() > 0) {
                for (size_t i = 0; i < _dataCollectors->size(); ++i) {
                    MyGraphicDataCollector* dc = &_dataCollectors->at(i);
                    if (dc->isPrintable()) {
                        thisDrawContext.SetPen(wxPen(dc->getColor(), 7));
                        thisDrawContext.DrawLine(legend_x, legend_y, legend_x + 7, legend_y);
                        thisDrawContext.SetPen(wxPen(dc->getColor(), 1));
                        thisDrawContext.DrawText(dc->getLegendDescription(), legend_x + 10, legend_y - 7);
                        legend_y += 15;
                        std::vector<wxPoint2DDouble> thisPointVector = DecimateSortedXY(dc->getDataXRange(this_x_min, this_x_max));
                        wxGraphicsPath path = thisGraphicContext->CreatePath();
                        bool first = true;

                        if (thisPaintStyle == DRAW_LARGE_POINTS) {
                            thisDrawContext.SetPen(wxPen(dc->getColor(), 3));
                        }
                        else if (thisPaintStyle == DRAW_EXTRA_LARGE_POINTS) {
                            thisDrawContext.SetPen(wxPen(dc->getColor(), 5));
                        }
                        else if (thisPaintStyle == DRAW_PATH) {
                            thisGraphicContext->SetPen(wxPen(dc->getColor(), 0));
                        }
                        else {
                            thisDrawContext.SetPen(wxPen(dc->getColor(), 2));
                        }

                        for (size_t j = 0; j < thisPointVector.size(); ++j) {
                            double x = thisPointVector[j].m_x;
                            double y = thisPointVector[j].m_y;
                            if (std::isnan(y) || std::isinf(y) || y < y_min || y > y_max) continue;
                            double sx = toScreen_x(x, x_min, scale_x, w);
                            double sy = toScreen_y(y, y_min, scale_y, h);
                            if (thisPaintStyle == DRAW_POINTS) {
                                thisDrawContext.DrawPoint(wxPoint(sx, sy));
                            }
                            else if (thisPaintStyle == DRAW_LARGE_POINTS) {
                                thisDrawContext.DrawLine(wxPoint(sx - 0.1, sy - 0.1), wxPoint(sx + 0.1, sy + 0.1));
                            }
                            else if (thisPaintStyle == DRAW_EXTRA_LARGE_POINTS) {
                                thisDrawContext.DrawEllipse(wxPoint(sx, sy), wxSize(0.5, 0.5));
                            }
                            else if (thisPaintStyle == DRAW_PATH) {
                                if (first) {
                                    path.MoveToPoint(sx, sy);
                                    first = false;
                                }
                                else {
                                    path.AddLineToPoint(sx, sy);
                                }
                            }
                            else {
                                thisDrawContext.DrawPoint(wxPoint(sx, sy));
                            }
                        }
                        if (thisPaintStyle == DRAW_PATH) {
                            thisGraphicContext->StrokePath(path);
                        }
                    }
                }
            }
            rstCaller();
            break;
        case DrawAdaptivePoint_fc:
            if (_DrawAdaptivePoint) {
                double x = _DrawAdaptivePoint->x;
                double y = _DrawAdaptivePoint->y;
                double sx = toScreen_x(x, x_min, scale_x, w);
                double sy = toScreen_y(y, y_min, scale_y, h);
                thisDrawContext.SetPen(wxPen(_mColor, 2));

                if (thisPaintStyle == DRAW_LARGE_POINTS) {
                    thisDrawContext.SetPen(wxPen(_mColor, 3));
                    //thisDrawContext.SetBrush(*wxRED_BRUSH);
                    thisDrawContext.DrawEllipse(wxPoint(sx, sy), wxSize(0.3, 0.3));
                }
                else if (thisPaintStyle == DRAW_EXTRA_LARGE_POINTS) {
                    thisDrawContext.SetPen(wxPen(_mColor, 5));
                    //thisDrawContext.SetBrush(*wxRED_BRUSH);
                    thisDrawContext.DrawEllipse(wxPoint(sx, sy), wxSize(0.5, 0.5));
                }
                else {
                    thisDrawContext.DrawPoint(wxPoint(sx, sy));
                }
            }
            rstCaller();
            break;
        case DrawBigPoint_fc:
            if (_DrawBigPoint) {


                double x = _DrawBigPoint->x;
                double y = _DrawBigPoint->y;
                double sx = toScreen_x(x, x_min, scale_x, w);
                double sy = toScreen_y(y, y_min, scale_y, h);
                thisDrawContext.SetPen(wxPen(_mColor, 3));
                //thisDrawContext.SetBrush(*wxRED_BRUSH);
                thisDrawContext.DrawEllipse(wxPoint(sx, sy), wxSize(0.3, 0.3));
            }
            rstCaller();
            break;
        case DrawCross_fc:
            if (_DrawCross) {
                double x = _DrawCross->x;
                double y = _DrawCross->y;
                double sx = toScreen_x(x, x_min, scale_x, w);
                double sy = toScreen_y(y, y_min, scale_y, h);
                thisDrawContext.SetPen(wxPen(_mColor, 3));
                thisDrawContext.DrawLine(sx - 5, sy - 5, sx + 5, sy + 5);
                thisDrawContext.DrawLine(sx - 5, sy + 5, sx + 5, sy - 5);
            }
            rstCaller();
            break;
        case DrawCircle_fc:
            if (_DrawCircle) {
                double x = _DrawCircle->x;
                double y = _DrawCircle->y;
                double sx = toScreen_x(x, x_min, scale_x, w);
                double sy = toScreen_y(y, y_min, scale_y, h);
                double sradius = _CircleRadius * scale_x; // assuming uniform scaling
                thisDrawContext.SetPen(wxPen(_mColor, 3));
                thisDrawContext.DrawEllipse(wxPoint(sx - sradius, sy - sradius), wxSize(2 * sradius, 2 * sradius));
            }
            rstCaller();
            break;
        case DrawLine_fc:
            if (_DrawLinePT1 && _DrawLinePT2) {
                double x1 = _DrawLinePT1->x;
                double y1 = _DrawLinePT1->y;
                double x2 = _DrawLinePT2->x;
                double y2 = _DrawLinePT2->y;
                double sx1 = to_screen_x(x1);
                double sy1 = to_screen_y(y1);
                double sx2 = to_screen_x(x2);
                double sy2 = to_screen_y(y2);
                thisDrawContext.SetPen(wxPen(_mColor, 3));
                thisDrawContext.DrawLine(sx1, sy1, sx2, sy2);
            }
            rstCaller();
            break;
        case DrawText_fc:
            if (_DrawTextPt && !_DrawTextStr.IsEmpty()) {
                double x = _DrawTextPt->x;
                double y = _DrawTextPt->y;
                double sx = toScreen_x(x, x_min, scale_x, w);
                double sy = toScreen_y(y, y_min, scale_y, h);
                thisDrawContext.SetFont(wxFont(10, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD));
                thisDrawContext.SetPen(wxPen(_mColor, 3));
                thisDrawContext.DrawText(_DrawTextStr, sx, sy);
            }
            rstCaller();
            break;
        case ClearDrawing_fc:
            SetBackgroundStyle(wxBG_STYLE_PAINT); // allows full custom paint
            thisDrawContext.Clear();
            this->Refresh();
            this->Update();
            rstCaller();
            break;
        default:
            rstCaller();
            break;
        }
        delete thisGraphicContext;
    }
}

void GraphPanel::OnDrawExample() {
    functions.clear();
    functionColors.clear();
    // Adding log(x) graph:
    functions.push_back([](double x) { return std::log(x); });
    functionColors.push_back(*wxBLUE);
    this->Refresh();

    // Adding sin(x) graph:
    functions.push_back([](double x) { return sin(x); });
    functionColors.push_back(*wxGREEN);
    this->Refresh();

    // Adding cos(x) graph:
    functions.push_back([](double x) { return cos(x); });
    functionColors.push_back(*wxRED);
    this->Refresh();
}

void GraphPanel::DrawAxis(wxAutoBufferedPaintDC& thisDrawContext) {
    bool newStyle = true;
    if (newStyle) {
        thisDrawContext.Clear();

        wxGraphicsContext* thisGraphicContext = wxGraphicsContext::Create(thisDrawContext);
        if (!thisGraphicContext) return;

        const int w = this->GetSize().GetWidth() - _XmarginOffset - _LegendOffset;
        const int h = this->GetSize().GetHeight() - _YmarginOffset;
        if (w <= 0 || h <= 0 || this_x_max <= this_x_min || this_y_max <= this_y_min || tickCountX <= 0 || tickCountY <= 0) {
            delete thisGraphicContext;
            return;
        }

        double x_min = this_x_min, x_max = this_x_max;
        double y_min = this_y_min, y_max = this_y_max;

        double scale_x = w / (x_max - x_min);
        double scale_y = h / (y_max - y_min);

        auto to_screen_x = [&](double x) {
            return (x - x_min) * scale_x + (_XmarginOffset / 2 + _LegendOffset - _legendCorrection);
            };
        auto to_screen_y = [&](double y) {
            return (h - (y - y_min) * scale_y) + _YmarginOffset / 2;
            };

        // Determine where to draw axes (clamp to edges if 0 is outside view)
        double xAxisScreenY = (0 >= y_min && 0 <= y_max) ? to_screen_y(0) : (y_max < 0 ? to_screen_y(y_max) : to_screen_y(y_min));
        double yAxisScreenX = (0 >= x_min && 0 <= x_max) ? to_screen_x(0) : (x_max < 0 ? to_screen_x(x_max) : to_screen_x(x_min));

        // Draw axes lines
        thisGraphicContext->SetPen(*wxBLACK_PEN);
        thisGraphicContext->StrokeLine(to_screen_x(x_min), xAxisScreenY, to_screen_x(x_max), xAxisScreenY); // X axis
        thisGraphicContext->StrokeLine(yAxisScreenX, to_screen_y(y_min), yAxisScreenX, to_screen_y(y_max)); // Y axis

        // X-axis ticks
        double stepX = (x_max - x_min) / tickCountX;
        for (double x = std::ceil(x_min / stepX) * stepX; x <= x_max; x += stepX) {
            double sx = to_screen_x(x);
            double sy = xAxisScreenY;
            if (std::fabs(x - 0.0) < 1e-12) continue; // skip zero label
            thisDrawContext.DrawLine(sx, sy - 3, sx, sy + 3);
            std::string axisNr = mUtils::adaptAxisNrToStr(x);
            thisDrawContext.DrawText(axisNr, sx - 10, sy + 5);
        }

        // Y-axis ticks
        double stepY = (y_max - y_min) / tickCountY;
        for (double y = std::ceil(y_min / stepY) * stepY; y <= y_max; y += stepY) {
            double sx = yAxisScreenX;
            double sy = to_screen_y(y);
            if (std::fabs(y - 0.0) < 1e-12) continue;
            thisDrawContext.DrawLine(sx - 3, sy, sx + 3, sy);
            std::string axisNr = mUtils::adaptAxisNrToStr(y);
            thisDrawContext.DrawText(axisNr, sx + 5, sy - 7);
        }

        // Axis labels
        thisDrawContext.DrawText(xAxisLabel, to_screen_x(x_max) + 5, xAxisScreenY - 20);
        thisDrawContext.DrawText(yAxisLabel, yAxisScreenX - 40, to_screen_y(y_max) - 5);
        delete thisGraphicContext;
    }
    else {
        thisDrawContext.Clear();

        wxGraphicsContext* thisGraphicContext = wxGraphicsContext::Create(thisDrawContext);

        //getting the size of the panel where to draw
        const int w = this->GetSize().GetWidth() - _XmarginOffset - _LegendOffset;
        const int h = this->GetSize().GetHeight() - _YmarginOffset;

        //getting the current axis limits
        double x_min = this_x_min, x_max = this_x_max;
        double y_min = this_y_min, y_max = this_y_max;


        //getting the scale factors for x and y
        double scale_x = w / (x_max - x_min);
        double scale_y = h / (y_max - y_min);

        auto to_screen_x = [&](double x) { return (x - x_min) * scale_x + (_XmarginOffset / 2 + _LegendOffset - _legendCorrection); };

        auto to_screen_y = [&](double y) { return (h - (y - y_min) * scale_y) + _YmarginOffset / 2; };


        // Axes
        thisGraphicContext->SetPen(*wxBLACK_PEN);
        thisGraphicContext->StrokeLine(to_screen_x(x_min), to_screen_y(0), to_screen_x(x_max), to_screen_y(0));
        thisGraphicContext->StrokeLine(to_screen_x(0), to_screen_y(y_min), to_screen_x(0), to_screen_y(y_max));
        // ------------------- X-axis ticks -------------------
        double stepX = (this_x_max - this_x_min) / tickCountX; // helper shown earlier
        for (double x = std::ceil(this_x_min / stepX) * stepX; x <= this_x_max; x += stepX) {
            double sx = toScreen_x(x, x_min, scale_x, w);
            double sy = to_screen_y(0);

            // Skip label if very close to Y-axis intersection
            if (std::fabs(x) < 1e-12) continue;

            thisDrawContext.DrawLine(sx, sy - 3, sx, sy + 3);
            std::string axisNr = mUtils::adaptAxisNrToStr(x);
            thisDrawContext.DrawText(axisNr, sx - 10, sy + 5);
        }

        // ------------------- Y-axis ticks -------------------
        double stepY = (this_y_max - this_y_min) / tickCountY;
        for (double y = std::ceil(this_y_min / stepY) * stepY; y <= this_y_max; y += stepY) {
            double sx = to_screen_x(0);
            double sy = toScreen_y(y, y_min, scale_y, h);

            // Skip label if very close to X-axis intersection
            if (std::fabs(y) < 1e-12) continue;

            thisDrawContext.DrawLine(sx - 3, sy, sx + 3, sy);
            std::string axisNr = mUtils::adaptAxisNrToStr(y);
            thisDrawContext.DrawText(axisNr, sx + 5, sy - 7);
        }


        // Axis names
        //thisDrawContext.SetPen(*wxBLUE_PEN);
        //thisDrawContext.SetTextForeground(*wxBLACK);
        /*
        thisDrawContext.DrawText("^", to_screen_x(0)-5, 0);       // X-axis label
        thisDrawContext.DrawText(">", w+5, to_screen_x(0));       // X-axis label
        */
        thisDrawContext.DrawText(xAxisLabel, w + _XmarginOffset + _LegendOffset / 4, to_screen_y(0) - 20);       // X-axis label
        thisDrawContext.DrawText(yAxisLabel, to_screen_x(0) - 40, 0);       // Y-axis label (top-left)
    }

}

double GraphPanel::toScreen_x(double x_val, double x_min, double x_scale, double width) {
    if (showLogScaleX) {
            if (x_val <= 0) x_val = 1e-12; // avoid log(0) or negative
            double log_x_min = std::log10(this_x_min > 0 ? this_x_min : 1e-12);
            double log_x_max = std::log10(this_x_max);
            double scale_x_log = width / (log_x_max - log_x_min);
            return (std::log10(x_val) - log_x_min) * scale_x_log + (_XmarginOffset / 2 + _LegendOffset - _legendCorrection);
    }
    else {
        return (x_val - x_min) * x_scale + (_XmarginOffset / 2 + _LegendOffset - _legendCorrection);
    }
}

double GraphPanel::toScreen_y(double y_val, double y_min, double y_scale, double height) {
    return (height - (y_val - y_min) * y_scale) + _YmarginOffset / 2;
}
