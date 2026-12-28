#ifndef LOGVIEWER_H
#define LOGVIEWER_H

#include <wx/wx.h>
#include <wx/file.h>
#include <wx/listctrl.h>
#include <wx/clipbrd.h>
#include <vector>
#include "mUtils.h"

/**
 * @class LogViewer
 * @brief A simple log viewer window implemented as a wxFrame.
 *
 * This class provides a GUI window with a list control to display log messages.
 * It supports copying rows to the clipboard, selecting all items, and maintains
 * a static buffer of logs across instances.
 */
class LogViewer : public wxFrame {
public:
    /**
     * @brief Construct a new LogViewer window.
     * @param parent The parent window.
     * @param title  The title of the log viewer frame.
     */
    LogViewer(wxWindow* parent, const wxString& title);

    /**
     * @brief Destroy the LogViewer object.
     *
     * Handles any optional cleanup (none currently required).
     */
    ~LogViewer();

    /**
     * @brief Handle window close events.
     * @param event The wxCloseEvent object.
     */
    void OnClose(wxCloseEvent& event);

    /**
     * @brief Add a new log message to the top of the log list.
     * @param newLog The log message to add.
     */
    void addLog(const wxString& newLog);

private:

	wxPanel* mainPanel;               ///< Main panel containing all controls

    wxButton* exportLogsInLogFile_bt; ///< Button to export logs to a file

    wxListCtrl* m_logListCtrl;  ///< List control used to display log messages.

    static std::vector<wxString> m_logBuffer; ///< Static buffer holding all log messages.

	void  appendExportLogsInLogFile(wxCommandEvent& event); ///< Export logs to a file.

    /**
     * @brief Handle key down events (used for shortcuts like copy/select all).
     * @param event The wxKeyEvent object.
     */
    void OnKeyDown(wxKeyEvent& event);

    /**
     * @brief Copy the currently selected row(s) to the clipboard.
     */
    void CopySelectedRow();

    /**
     * @brief Handle mouse movement over the log list.
     * @param event The wxMouseEvent object.
     */
    void OnMouseMove(wxMouseEvent& event);

    /**
     * @brief Select all items in the log list.
     */
    void SelectAllItems();

    /**
     * @brief Populate the log list control with contents from m_logBuffer.
     */
    void populateLogList();
};

#endif // LOGVIEWER_H
