#include "GraphRangeDialog.h"


GraphRangeDialog::GraphRangeDialog(wxWindow* parent, double xMin, double xMax, double yMin, double yMax, 
                                    int xTicks, int yTicks, wxString& XAxisVal, wxString& YAxisVal)
        : wxDialog(parent, wxID_ANY, "Set Graph Ranges & Ticks",
            wxDefaultPosition,
            wxDefaultSize,  // let sizers decide!
            wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER)
{
    wxBoxSizer* mainSizer = new wxBoxSizer(wxVERTICAL);
    wxBoxSizer* DataSizers = new wxBoxSizer(wxHORIZONTAL);
    wxBoxSizer* leftSizer = new wxBoxSizer(wxVERTICAL);
    wxBoxSizer* rightSizer = new wxBoxSizer(wxVERTICAL);
    // Input fields
    xMinCtrl = AddInput(leftSizer, "min Value for X", true, true, xMin);
    xMaxCtrl = AddInput(leftSizer, "MAX Value for X", true, false, xMax);
    yMinCtrl = AddInput(leftSizer, "min Value for Y", true, true, yMin);
    yMaxCtrl = AddInput(leftSizer, "MAX Value for Y", true, false, yMax);

    xTicksCtrl = AddInput(rightSizer, "Nr of marks for X Axis:", false, false, xTicks);
    yTicksCtrl = AddInput(rightSizer, "Nr of marks for Y Axis:", false, false, yTicks);

	wxStaticText* xLabel = new wxStaticText(this, wxID_ANY, "X Axis Label:");
	wxStaticText* yLabel = new wxStaticText(this, wxID_ANY, "Y Axis Label:");

    m_XAxisLabelCtrl = new wxTextCtrl(this, wxID_ANY, XAxisVal, wxDefaultPosition, wxSize(15, 20));
    m_YAxisLabelCtrl = new wxTextCtrl(this, wxID_ANY, YAxisVal, wxDefaultPosition, wxSize(15, 20));

    wxBoxSizer* XAxis = new wxBoxSizer(wxHORIZONTAL);
    wxBoxSizer* YAxis = new wxBoxSizer(wxHORIZONTAL);
    XAxis->Add(xLabel, 5, wxALIGN_CENTER_VERTICAL | wxALL, 3);
    XAxis->Add(m_XAxisLabelCtrl, 4, wxALL, 3);
    YAxis->Add(yLabel, 5, wxALIGN_CENTER_VERTICAL | wxALL, 3);
    YAxis->Add(m_YAxisLabelCtrl, 4, wxALL, 3);

    wxBoxSizer* Axis = new wxBoxSizer(wxVERTICAL);
    Axis->Add(XAxis, 0, wxEXPAND);
    Axis->Add(YAxis, 0, wxEXPAND);
	rightSizer->Add(Axis, 0, wxEXPAND);

    DataSizers->Add(leftSizer, 1, wxEXPAND | wxALL, 10);
    DataSizers->Add(rightSizer, 1, wxEXPAND | wxALL, 10);
	mainSizer->Add(DataSizers, 1, wxEXPAND | wxALL, 0);



    // OK / Cancel buttons
    mainSizer->Add(CreateSeparatedButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxALL, 10);

    SetSizerAndFit(mainSizer);
}

// Read values (returns false if conversion fails)
bool GraphRangeDialog::GetValues(double& xMin, double& xMax, double& yMin, double& yMax,
                                int& xTicksN, int& xTicksP, wxString& XAxisVal, wxString& YAxisVal)
{
    if (!xMinCtrl->GetValue().ToDouble(&xMin)) return false;
    if (!xMaxCtrl->GetValue().ToDouble(&xMax)) return false;
    if (!yMinCtrl->GetValue().ToDouble(&yMin)) return false;
    if (!yMaxCtrl->GetValue().ToDouble(&yMax)) return false;

    if (!xTicksCtrl->GetValue().ToInt((int*)&xTicksN)) return false;
    if (!yTicksCtrl->GetValue().ToInt((int*)&xTicksP)) return false;
	XAxisVal = m_XAxisLabelCtrl->GetValue();
	YAxisVal = m_YAxisLabelCtrl->GetValue();

    return true;
}

wxTextCtrl* GraphRangeDialog::AddInput(wxBoxSizer* sizer, const wxString& label, bool isDouble, bool isNegative, double DefaultValue)
{
    wxValidator* validator = nullptr;
    wxString DefaultValueStr = "";
    if (isDouble) {


        if (abs(DefaultValue) < 1e-15) {
            if (isNegative) {
                DefaultValue = -1e-15;
            }
            else {
                DefaultValue = 1e-15;
            }
            auto* val = new wxFloatingPointValidator<double>(2);
            validator = val;
            DefaultValueStr = wxString::Format("%.2f", DefaultValue);
        }

        if (DefaultValue < 0.01) {
            auto* val = new wxFloatingPointValidator<double>(15);
            validator = val;
            DefaultValueStr = wxString::Format("%.15f", DefaultValue);
        }
        else {
            auto* val = new wxFloatingPointValidator<double>(2);
            validator = val;
            DefaultValueStr = wxString::Format("%.2f", DefaultValue);
        }
    }
    else {
		DefaultValueStr = wxString::Format("%d", (int)DefaultValue);
        auto* val = new wxIntegerValidator<int>;
        validator = val;
    }
    wxBoxSizer* row = new wxBoxSizer(wxHORIZONTAL);
    row->Add(new wxStaticText(this, wxID_ANY, label), 5, wxALIGN_CENTER_VERTICAL | wxALL, 3);
    wxTextCtrl* ctrl = new wxTextCtrl(this, wxID_ANY, DefaultValueStr, wxDefaultPosition, wxSize(25,20), 0, *validator);
    row->Add(ctrl, 4, wxALL, 3);
    sizer->Add(row, 0, wxEXPAND);
    return ctrl;
}
