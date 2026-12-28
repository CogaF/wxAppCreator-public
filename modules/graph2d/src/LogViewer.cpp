#include "LogViewer.h"

std::vector<wxString> LogViewer::m_logBuffer;

LogViewer::LogViewer(wxWindow* parent, const wxString& title)
    : wxFrame(parent, wxID_ANY, title, wxDefaultPosition, wxSize(750, 250)) {

    wxIcon appIcon;
    appIcon = wxIcon("IDI_APPICON_RES", wxICON_DEFAULT_TYPE, 16, 16);
    SetIcon(appIcon);


	mainPanel = new wxPanel(this, wxID_ANY);
	wxBoxSizer* mainSizer = new wxBoxSizer(wxVERTICAL);
	wxBoxSizer* buttonSizer = new wxBoxSizer(wxHORIZONTAL);
	wxBoxSizer* logListSizer = new wxBoxSizer(wxVERTICAL);
	// adding button to export logs to a file on top before the list control
	exportLogsInLogFile_bt = new wxButton(mainPanel, windowIDs::ID_LOG_VIEWER_EXPORT_BUTTON, "Export Logs to File", wxPoint(10, 10), wxSize(150, 30));

    // Create a list control (wxLC_REPORT style for tabular format)
    m_logListCtrl = new wxListCtrl(mainPanel, wxID_ANY, wxDefaultPosition, wxDefaultSize,
        wxLC_REPORT | wxLC_HRULES | wxLC_VRULES | wxLC_AUTOARRANGE);
    buttonSizer->Add(exportLogsInLogFile_bt, 1, wxEXPAND | wxALL, 3);
    logListSizer->Add(m_logListCtrl, 1, wxEXPAND | wxALL, 3);
    mainSizer->Add(logListSizer, 1, wxEXPAND | wxALL, 0);
    mainSizer->Add(buttonSizer, 0, wxEXPAND | wxALL, 0);
    // Add columns to the list (e.g., Timestamp and Message)
    m_logListCtrl->InsertColumn(0, "Timestamp", wxLIST_FORMAT_LEFT, 75);
    m_logListCtrl->InsertColumn(1, "Log Message", wxLIST_FORMAT_LEFT, 850);
    // Populate the log list with previous logs (if any)

    m_logListCtrl->Bind(wxEVT_KEY_DOWN, &LogViewer::OnKeyDown, this);
    m_logListCtrl->Bind(wxEVT_MOTION, &LogViewer::OnMouseMove, this);
    Bind(wxEVT_CLOSE_WINDOW, &LogViewer::OnClose, this);
    Bind(wxEVT_BUTTON, &LogViewer::appendExportLogsInLogFile, this, windowIDs::ID_LOG_VIEWER_EXPORT_BUTTON);
    populateLogList();
	mainPanel->SetSizer(mainSizer);
}

// Function to add a new log entry
void LogViewer::addLog(const wxString& logMessage) {
    wxDateTime currentTime = wxDateTime::Now(); // Get the current time
    wxString timestamp = currentTime.FormatISOTime(); // Format the timestamp

    // Store the log in the static buffer (persist even after the frame is destroyed)
    m_logBuffer.insert(m_logBuffer.begin(), timestamp + ": " + logMessage); // Insert at the top

    // Insert the log entry at the top of the list control (index 0)
    long itemIndex = m_logListCtrl->InsertItem(0, timestamp);
    m_logListCtrl->SetItem(itemIndex, 1, logMessage);

    Bind(wxEVT_CLOSE_WINDOW, &LogViewer::OnClose, this);

    // Ensure the new item is visible by ensuring it's scrolled to the top
    m_logListCtrl->EnsureVisible(itemIndex);
}

// Populate the list with the previous logs from the static buffer
void LogViewer::populateLogList() {
    //this.update();
    for (const auto& logMessage : m_logBuffer) {
        wxDateTime currentTime = wxDateTime::Now(); // Get the current time
        wxString timestamp = currentTime.FormatISOTime(); // Format the timestamp

        long itemIndex = m_logListCtrl->InsertItem(0, timestamp);
        m_logListCtrl->SetItem(itemIndex, 1, logMessage);
    }
}

// Destructor (optional cleanup if needed)
LogViewer::~LogViewer() {
    // Optional: Do any necessary cleanup here
}

void LogViewer::OnClose(wxCloseEvent& event) {
    // Ensure proper cleanup of any resources, if necessary.
    // For example, you could choose to empty the log buffer if needed:
    // m_logBuffer.clear();

    // Properly destroy the frame
    this->Hide();
}

//Catching Ctrl+A and Ctrl+C for select all or copy 
void LogViewer::OnKeyDown(wxKeyEvent& event) {
    if (event.ControlDown() && event.GetKeyCode() == 'A') {  // Detect Ctrl+A
        SelectAllItems();
    }
    else if (event.ControlDown() && event.GetKeyCode() == 'C') {  // Detect Ctrl+C
        CopySelectedRow();
    }
    else {
        event.Skip();  // Let other key events process normally
    }
}

//Doing the actual selection of all rows
void LogViewer::SelectAllItems() {
    long itemIndex = -1;
    while ((itemIndex = m_logListCtrl->GetNextItem(itemIndex, wxLIST_NEXT_ALL)) != wxNOT_FOUND) {
        // Select the item by setting its state to selected
        m_logListCtrl->SetItemState(itemIndex, wxLIST_STATE_SELECTED, wxLIST_STATE_SELECTED);
    }
}

void LogViewer::OnMouseMove(wxMouseEvent& event) {
    int flags;  // Placeholder for hit-test flags
    long itemIndex = m_logListCtrl->HitTest(event.GetPosition(), flags);

    if (itemIndex >= 0) {  // If a valid row is found
        wxString fullText = m_logListCtrl->GetItemText(itemIndex, 0) + "\n" + m_logListCtrl->GetItemText(itemIndex, 1);  // Assume column 1
        m_logListCtrl->SetToolTip(fullText);  // Show full text as tooltip
    }
    else {
        m_logListCtrl->SetToolTip("");  // Clear tooltip when not hovering over an item
    }

    event.Skip();  // Allow further event processing
}

void LogViewer::CopySelectedRow() {
    wxString allSelectedRows;

    // Start iterating through all selected rows
    long itemIndex = -1;
    while ((itemIndex = m_logListCtrl->GetNextItem(itemIndex, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED)) != wxNOT_FOUND) {
        wxString rowText;

        // Get the text for each column in the row
        for (int col = 0; col < m_logListCtrl->GetColumnCount(); col++) {
            rowText += m_logListCtrl->GetItemText(itemIndex, col);
            if (col < m_logListCtrl->GetColumnCount() - 1)
                rowText += "\t";  // Tab-separated for easy pasting into spreadsheets
        }

        allSelectedRows += rowText + "\n";  // Add the row to the final result with a newline
    }

    // If no rows are selected, return early
    if (allSelectedRows.IsEmpty())
        return;

    // Copy to clipboard
    if (wxTheClipboard->Open()) {
        wxTheClipboard->SetData(new wxTextDataObject(allSelectedRows));
        wxTheClipboard->Close();
    }
}

void LogViewer::appendExportLogsInLogFile(wxCommandEvent& event) {
    wxFileDialog saveFileDialog(this, _("Save Log file"), "", "",
        "Text files (*.log)|*.log|All files (*.*)|*.*", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (saveFileDialog.ShowModal() == wxID_CANCEL)
        return;     // the user changed idea...
    // save the current contents in the file
    wxString filePath = saveFileDialog.GetPath();
    wxFile file(filePath, wxFile::write_append);
    if (!file.IsOpened()) {
        mUtils::printDebug(wxString::Format("Cannot save current data in file '%s'.", filePath).ToStdString());
        return;
    }
    // Adding the date and time of export at the top of the log file
    wxString currentTime = mUtils::timeString(); // Get the current time
    file.Write(currentTime + "\n"); // Write the current time to the file
    for (const auto& logMessage : m_logBuffer) {
        file.Write(logMessage + "\n");
    }
    file.Close();
}