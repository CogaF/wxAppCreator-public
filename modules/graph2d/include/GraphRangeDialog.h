#pragma once

#include <wx/dialog.h>
#include <wx/sizer.h>
#include <wx/textctrl.h>
#include <wx/stattext.h>
#include <wx/button.h>
#include <wx/valnum.h>
#include "mUtils.h"

/**
 * @class GraphRangeDialog
 * @brief A dialog window that allows the user to configure graph ranges,
 *        axis ticks, and axis labels.
 *
 * This dialog provides text input fields for specifying minimum/maximum
 * values of X and Y axes, the number of ticks, and axis labels.
 */
class GraphRangeDialog : public wxDialog {
public:
    /**
     * @brief Construct a new Graph Range Dialog.
     * @param parent Parent wxWindow.
     * @param xMin Initial minimum value for X-axis.
     * @param xMax Initial maximum value for X-axis.
     * @param yMin Initial minimum value for Y-axis.
     * @param yMax Initial maximum value for Y-axis.
     * @param xTicks Initial number of ticks on the X-axis.
     * @param yTicks Initial number of ticks on the Y-axis.
     * @param XAxisVal Reference to a string holding the X-axis label.
     * @param YAxisVal Reference to a string holding the Y-axis label.
     */
    GraphRangeDialog(wxWindow* parent, double xMin, double xMax, double yMin, double yMax,
        int xTicks, int yTicks, wxString& XAxisVal, wxString& YAxisVal);

    /**
     * @brief Retrieve values from the dialog inputs.
     * @param[out] xMin Minimum X-axis value.
     * @param[out] xMax Maximum X-axis value.
     * @param[out] yMin Minimum Y-axis value.
     * @param[out] yMax Maximum Y-axis value.
     * @param[out] xTicksN Number of ticks on the X-axis.
     * @param[out] xTicksP Number of ticks on the Y-axis.
     * @param[out] XAxisVal Label for the X-axis.
     * @param[out] YAxisVal Label for the Y-axis.
     * @return true if conversion of values succeeded, false otherwise.
     */
    bool GetValues(double& xMin, double& xMax, double& yMin, double& yMax,
        int& xTicksN, int& xTicksP, wxString& XAxisVal, wxString& YAxisVal);

private:
    /**
     * @brief Create a labeled text input control and add it to the given sizer.
     * @param sizer Parent sizer to which the input will be added.
     * @param label Label text to display.
     * @param isDouble Whether the value should be validated as a double.
     * @param isNegative Whether negative values are allowed.
     * @param DefaultValue Default value to display in the control.
     * @return Pointer to the created wxTextCtrl.
     */
    wxTextCtrl* AddInput(wxBoxSizer* sizer, const wxString& label, bool isDouble, bool isNegative, double DefaultValue);

    wxTextCtrl* xMinCtrl; ///< Input control for X-axis minimum value.
    wxTextCtrl* xMaxCtrl; ///< Input control for X-axis maximum value.
    wxTextCtrl* yMinCtrl; ///< Input control for Y-axis minimum value.
    wxTextCtrl* yMaxCtrl; ///< Input control for Y-axis maximum value.

    wxTextCtrl* xTicksCtrl; ///< Input control for number of ticks on X-axis.
    wxTextCtrl* yTicksCtrl; ///< Input control for number of ticks on Y-axis.

    wxTextCtrl* m_XAxisLabelCtrl; ///< Input control for X-axis label.
    wxTextCtrl* m_YAxisLabelCtrl; ///< Input control for Y-axis label.

    wxString* XAxisVal; ///< Pointer to X-axis label string (external reference).
    wxString* YAxisVal; ///< Pointer to Y-axis label string (external reference).
};
