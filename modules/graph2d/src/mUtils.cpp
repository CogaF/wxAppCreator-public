#include "mUtils.h"


namespace mEvt{

	
///----------------------------------------------------------------------------------------------------
/// wxTHREAD EVENTS DECLARATION
/// 	these events are intended to be used for data/actions that cross thread boundaries, 
///		for example data received from the serial port sending the message to another thread
/// 	that will process it and take the proper actions including that of updating the GUI.
/// 	Whenever you see that an event is lunched from thread A and the function bounded 
/// 	to that event is executed in thread B, then that event should be declared in this section.
/// 	Propagation is direct to the functions bounded to the event, it is not propagated to the 
///		parent windows as the wxCOMMAND EVENTS are, so it is not needed to call event.Skip() 
///		in the functions that catch these events.
/// 
/// 	--After further analysis having command events is not wise because they can cause issues
/// 		when used in a multithreaded environment, so it is better to use only thread events
/// 	ATTENTION: these events do not propagate in a brodcast manner, simply binding to them
///				Won't work, you need to set the currect parent handler of the function that
/// 			is bound to the event, e.g. if a thread T1 launches an event that is caught	
/// 			in the thread T2 that has a parent handler P2, then the event must be sent to P2
///				if you need it to be caught also in T3 with parent handler P3, then T1 must 
///				send the event also to P3 and so on and of course if this needs to be used
/// 			in the mainWindow thread then must send the event also to the main frame handler.
///----------------------------------------------------------------------------------------------------

	// ALARMS EVENTS
		wxDEFINE_EVENT(myEVT_THR_ADD_ALARM,							wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_UPDATE_ALARMS,						wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_COLLECTOR_UPDATE_ALARMS_THREAD,	wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_ALARM_TRIGGERED,					wxThreadEvent);

	// GRAPHICS EVENTS												   
		wxDEFINE_EVENT(myEVT_THR_GRAPH_NEW_DATA_WPL,				wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_GRAPH_NEW_DATA,					wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_GRAPH_GUI_UPDATED,					wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_UPDATE_STATUSBAR_WPL,				wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_UPDATE_STATUSBAR,					wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_DBG_MSG_WPL,						wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_RLS_MSG_WPL,						wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_GENERAL_ALARM_WPL,					wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_GENERAL_ALARM,						wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_MOUSE_CLICKED,						wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_TH_DATACHECK_FINISHED,				wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_TH_START_DATACHECK,				wxThreadEvent);

	// mwGeneratorsHandler EVENTS									   
		wxDEFINE_EVENT(myEVT_THR_mwGensHnd_ID_ASSIGNED,				wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwGensHnd_ERROR_OCCURRED,			wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwGensHnd_STATE_CHANGED,			wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwGensHnd_CONNECTION_LOST,			wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwGensHnd_CONNECTION_RESTORED,		wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwGensHnd_DATA_UPDATED,			wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwGensHnd_CONNECT,					wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwGensHnd_DISCONNECT,				wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwGensHnd_START_DATAUPDATE,		wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwGensHnd_STOP_DATAUPDATE,			wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwGensHnd_SEND_COMMAND,			wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwGensHnd_PROCESS_INCOMING_,		wxThreadEvent);

	// mwManager EVENTS												   
		wxDEFINE_EVENT(myEVT_THR_mwManager_ID_ASSIGNED,				wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwManager_ERROR_OCCURRED,			wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwManager_STATE_CHANGED,			wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwManager_CONNECTION_LOST,			wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwManager_CONNECTION_RESTORED,		wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwManager_DATA_UPDATED,			wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwManager_CONNECT,					wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwManager_DISCONNECT,				wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwManager_START_DATAUPDATE,		wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwManager_STOP_DATAUPDATE,			wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwManager_SEND_COMMAND,			wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwManager_PROCESS_INCOMING_,		wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwManager_COMMAND_OUT,				wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_mwManager_COMMAND_IN,				wxThreadEvent);

	// SERIAL COMMUNICATION THREAD EVENTS
		wxDEFINE_EVENT(myEVT_THR_SER_START,							wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_SER_STOP,							wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_SER_STARTED,						wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_SER_STOPPED,						wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_SER_GENERIC_WPL,					wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_SER_SEND_WPL,						wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_SER_RECEIVED_WPL,					wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_SER_INCOMING_OK,					wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_SER_OUTGOING_OK,					wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_SER_RX,							wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_SER_TX,							wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_SER_INCOMING_ERROR,				wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_SER_OUTGOING_ERROR,				wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_SER_CONNECTION_OPENED,				wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_SER_CONNECTION_CLOSED,				wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_SER_CONNECTION_RESTORED,			wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_SER_CONNECTION_ERROR,				wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_SER_OPEN_ERROR,					wxThreadEvent);
		wxDEFINE_EVENT(myEVT_THR_SER_CLOSE_ERROR,					wxThreadEvent);
}

// useless redifinition of my colours
/*
namespace mCol{
	
/// Colors
	wxColour mCol::RED_COL				= wxColour(255,		0,		0);
	wxColour mCol::GREEN_COL			= wxColour(0,		255,	0);
	wxColour mCol::BLUE_COL				= wxColour(0,		0,		255);
	wxColour mCol::YELLOW_COL			= wxColour(255,		255,	0);
	wxColour mCol::ORANGE_COL			= wxColour(255,		165,	0);
	wxColour mCol::PURPLE_COL			= wxColour(128,		0,		128);
	wxColour mCol::CYAN_COL				= wxColour(0,		255,	255);
	wxColour mCol::PINK_COL				= wxColour(255,		192,	203);
	wxColour mCol::BROWN_COL			= wxColour(165,		42,		42);
	wxColour mCol::TEAL_COL				= wxColour(0,		128,	128);
	wxColour mCol::OLIVE_COL			= wxColour(128,		128,	0);
	wxColour mCol::MAGENTA_COL			= wxColour(255,		0,		255);
	wxColour mCol::DARKGREEN_COL		= wxColour(0,		128,	0);
	wxColour mCol::NAVY_COL				= wxColour(0,		0,		128);
	wxColour mCol::GOLD_COL				= wxColour(255,		215,	0);
	wxColour mCol::LIGHTBLUE_COL		= wxColour(173,		216,	230);
	wxColour mCol::INDIGO_COL			= wxColour(75,		0,		130);
	wxColour mCol::CRIMSON_COL			= wxColour(220,		20,		60);
	wxColour mCol::YELLOWGREEN_COL		= wxColour(154,		205,	50);
	wxColour mCol::CHOCOLATE_COL		= wxColour(210,		105,	30);
	wxColour mCol::DEEPSKYBLUE_COL		= wxColour(0,		191,	255);
	wxColour mCol::DEEPPINK_COL			= wxColour(255,		20,		147);
	wxColour mCol::SEAGREEN_COL			= wxColour(46,		139,	87);
	wxColour mCol::CORNFLOWERBLUE_COL	= wxColour(100,		149,	237);
	wxColour mCol::ORCHID_COL			= wxColour(218,		112,	214);
	wxColour mCol::SLATEGRAY_COL		= wxColour(112,		128,	144);
	wxColour mCol::SANDYBROWN_COL		= wxColour(244,		164,	96);
	wxColour mCol::DARKSLATEGRAY_COL	= wxColour(47,		79,		79);
	wxColour mCol::MEDIUMSLATEBLUE_COL	= wxColour(123,		104,	238);
	wxColour mCol::MEDIUMVIOLETRED_COL	= wxColour(199,		21,		133);

}
*/

/// ------------------------------------------------
/// Initialization of static members
/// ------------------------------------------------

/// variables
	std::vector<mUtils::Alarm*>*    mUtils::alarms = new std::vector<mUtils::Alarm*>();
	std::vector<std::string>*	    mUtils::alarmsFiredInfo = new std::vector<std::string>();			///< Vector of strings containing information about fired alarms
	std::vector<bool>*			    mUtils::alarmsFiredInfo_printed = new std::vector<bool>();			///< Vector of strings containing information about fired alarms
	int                             mUtils::alarmsFired = 0;						                    ///< Number of alarms fired since application started
	bool                            mUtils::_mwOperandsVectorInitialized = false;                       ///< Flag to indicate if the mwOperandsVector has been initialized
	bool                            mUtils::_mwPhaseShifterOperandsVectorInitialized = false;           ///< Flag to indicate if the mwOperandsVector has been initialized
	mUtils::mwPayloadBitOrder		mUtils::globalPayloadBitOrder = mUtils::mwPayloadBitOrder::mw_PAYLOAD_LSB_TYPE_0_1_2;

	const uint8_t					mUtils::mw_MAX_COMMANDS_QUEUED = 0xFF;
	const std::unordered_map<uint8_t, std::string> mUtils::mwOperandsName = {
						{0x01, "MW_OPERAND_TEMPERATURE"},
						{0x02, "MW_OPERAND_FW_POWER"},
						{0x03, "MW_OPERAND_REFLECTED_POWER"},
						{0x04, "MW_OPERAND_SUPPLY_VOLTAGE"},
						{0x05, "MW_OPERAND_DC_CURRENT"},
						{0x06, "MW_OPERAND_PLL_LOCK_STATUS"},
						{0x07, "MW_OPERAND_NOPH_CONTROL_SET_PH_PWM"},
						{0x08, "MW_OPERAND_FREQUENCY"},
						{0x09, "MW_OPERAND_TARGET_POWER"},
						{0x0A, "MW_OPERAND_PULSE_PARAMS_PHNO"},
						{0x0B, "MW_OPERAND_ON_OFF"},
						{0x0C, "MW_OPERAND_FOLDBACK_STATUS_PHNO"},
						{0x0D, "MW_OPERAND_FOLDBACK_THRESHOLD_PHNO"},
						{0x0E, "MW_OPERAND_INTERLOCK_STATUS_PHNO"},
						{0x0F, "MW_OPERAND_EXTERNAL_CONTROL_PHNO"},
						{0x15, "MW_OPERAND_VERSION_INFO"},
						{0x16, "MW_OPERAND_STATUS"},
						{0xFF, "MW_OPERAND_INVALID"},
	};
	const std::unordered_map<uint8_t, std::string> mUtils::mwPhShifterOperandsName = {
						{0x01, "MW_PHASE_SHIFTER_OPERAND_TEMPERATURE"},
						{0x03, "MW_PHASE_SHIFTER_OPERAND_OSC_AMPLITUD"},
						{0x04, "MW_PHASE_SHIFTER_OPERAND_OSC_FREQUENC"},
						{0x05, "MW_PHASE_SHIFTER_OPERAND_OSC_PHASE"},
						{0x06, "MW_PHASE_SHIFTER_OPERAND_OSC_ON_OFF"},
						{0x07, "MW_PHASE_SHIFTER_OPERAND_OSC_PLL_STATUS"},
						{0x08, "MW_PHASE_SHIFTER_OPERAND_SYNC_MODE"},
						{0x09, "MW_PHASE_SHIFTER_OPERAND_INTERLOCK"},
						{0x0A, "MW_PHASE_SHIFTER_OPERAND_ALARM"},
						{0x0B, "MW_PHASE_SHIFTER_OPERAND_ON_OFF"},
						{0x15, "MW_PHASE_SHIFTER_OPERANDVERSION_INFO"},
						{0x16, "MW_PHASE_SHIFTER_OPERANDSTATUS"},
						{0xFF, "MW_PHASE_SHIFTER_OPERAND_INVALID"},
	};
	const std::unordered_map<uint8_t, std::string> mUtils::mwOptionsInName = {
						{0b00000000, "MW_OPTION_IN_N_ALM_N_TRG"},
						{0b00000001, "MW_OPTION_IN_N_ALM_Y_TRG"},
						{0b00000010, "MW_OPTION_IN_Y_ALM_N_TRG_INVALID"},
						{0b00000011, "MW_OPTION_IN_Y_ALM_Y_TRG"},
						{0b00000100, "MW_OPTION_IN_VALUE"},
						{0b00000101, "MW_OPTION_IN_TUNE"},
						{0b00000110, "MW_OPTION_IN_MIN"},
						{0b00000111, "MW_OPTION_IN_MAX"},
						{0b11111111, "MW_OPTION_IN_INVALID"},
	};
	const std::unordered_map<uint8_t, std::string> mUtils::mwOptionsOutName = {
						{0b00000100, "MW_OPTION_OUT_VALUE"},
						{0b00000101, "MW_OPTION_OUT_TUNE"},
						{0b00000110, "MW_OPTION_OUT_MAX"},
						{0b00000111, "MW_OPTION_OUT_MIN"},
						{0b11111111, "MW_OPTION_OUT_INVALID"},
	};
	const std::unordered_map<uint8_t, std::string> mUtils::mwTypesOutName = {
						{0x00, "MW_TYPE_OUT_GET"},
						{0x01, "MW_TYPE_OUT_SET"},
						{0x02, "MW_TYPE_OUT_RESET"},
						{0xFF, "MW_TYPE_OUT_INVALID"},
	};
	const std::unordered_map<uint8_t, std::string> mUtils::mwTypesInName = {
					   {0b000,		"MW_TYPE_RESET_REPLY"},
					   {0b001,		"MW_TYPE_READ_REPLY"},
					   {0b010,		"MW_TYPE_WRITE_REPLY"},
					   {0b011,		"MW_TYPE_CRC_ERROR_REPLY"},
					   {0b100,		"MW_TYPE_TYPE_ERROR_REPLY"},
					   {0b101,		"MW_TYPE_ID_ERROR_REPLY"},
					   {0b110,		"MW_TYPE_OPERAND_ERROR_REPLY"},
					   {0b111,		"MW_TYPE_VALUE_SET_ERROR_REPLY"},
					   {0b111111,	"MW_TYPE_INVALID"},
	};
	const std::unordered_map<uint8_t, std::string> mUtils::mwPayloadValueTpNames = {
						{0x00, "MW_PAYLOAD_VALUE_IS_FLOAT"},
						{0x01, "MW_PAYLOAD_VALUE_IS_BOOL"},
						{0x02, "MW_PAYLOAD_VALUE_IS_INTEGER"},
						{0x03, "MW_PAYLOAD_VALUE_IS_STRING"},
						{0x04, "MW_PAYLOAD_VALUE_IS_ARRAY"},
						{0xFF, "MW_PAYLOAD_VALUE_IS_INVALID"},
	};
	std::vector<mUtils::operandInfo_struct> mUtils::mwOperands_vec = std::vector<mUtils::operandInfo_struct>();
	std::vector<mUtils::phaseShifterOperandInfo_struct> mUtils::mwPhShifterOperands_vec = std::vector<mUtils::phaseShifterOperandInfo_struct>();
	uint64_t mUtils::mw_PAYLOAD_INVALID_ERROR = 0xFFFFFFFFFFFF;



mUtils::mUtils() {
    // Constructor
}
/// ------------------------------------------------
/// MW Payload Utils
/// ------------------------------------------------

	// get string from generic unordered map of strings
	std::string mUtils::getStringFromVector(uint8_t indexToearch, std::unordered_map<uint8_t, std::string> mapToSearch) {
		if (auto thisType = mapToSearch.find(indexToearch); thisType != mapToSearch.end())
			return thisType->second;
		return "MW_FOUND_NO_MATCH_IN_MAP";
	}
	
	
    // Get MW Types Out Name
    std::string mUtils::getTypesOutName(uint8_t typeValue)
    {
        if (auto thisType = mwTypesOutName.find(typeValue); thisType != mwTypesOutName.end())
            return thisType->second;
        return "MW_UNKNOWN_INVALID_OUT_TYPE";
    }
    // Get MW Types In Name
    std::string mUtils::getTypesInName(uint8_t typeValue)
    {
        if (auto thisType = mwTypesInName.find(typeValue); thisType != mwTypesInName.end())
            return thisType->second;
        return "MW_UNKNOWN_INVALID_IN_TYPE";
    }
    // Get MW Operands Name
    std::string mUtils::getOperandsName(uint8_t operandValue)
    {
        if (auto thisOpearand = mwOperandsName.find(operandValue); thisOpearand != mwOperandsName.end())
            return thisOpearand->second;
        return "MW_UNKNOWN_INVALID_OPERAND";
    }
	// Get MW Phase shifter Operands Name
	std::string mUtils::getPhShifterOperandsName(uint8_t operandValue)
	{
		if (auto thisOpearand = mwPhShifterOperandsName.find(operandValue); thisOpearand != mwPhShifterOperandsName.end())
			return thisOpearand->second;
		return "MW_UNKNOWN_INVALID_PH_SHIFTER_OPERAND";
	}
    // Get MW options out name
    std::string mUtils::getOptionsOutName(uint8_t optionValue)
    {
        if (auto thisOption = mwOptionsOutName.find(optionValue); thisOption != mwOptionsOutName.end())
            return thisOption->second;
        return "MW_UNKNOWN_INVALID_OUT_OPTION";
    }
    // Get MW options in name
    std::string mUtils::getOptionsInName(uint8_t optionValue)
    {
        if (auto thisOption = mwOptionsInName.find(optionValue); thisOption != mwOptionsInName.end())
            return thisOption->second;
        return "MW_UNKNOWN_INVALID_IN_OPTION";
    }
    // Get MW Payload Value Type Name
    std::string mUtils::getPayloadValueTpName(uint8_t payloadValueType)
    {
        if (auto valType = mwPayloadValueTpNames.find(payloadValueType); valType != mwPayloadValueTpNames.end())
            return valType->second;
        return "MW_UNKNOWN_INVALID_PAYLOAD_VALUE_TYPE";
    }

/// END OF MW Payload Utils
///------------------------------------------------



/// ------------------------------------------------
/// OLD Payload Utils
/// ------------------------------------------------
/*
std::string mUtils::getNoPhOperandName(uint8_t operandValue)
{
    if (auto thisOpearand = mwNoPhOperandNames.find(operandValue); thisOpearand != mwNoPhOperandNames.end())
        return thisOpearand->second;
    return "UNKNOWN_INVALID";
}

std::string mUtils::getPhOperandName(uint8_t operandValue)
{
    if (auto thisOpearand = mwNoPhOperandNames.find(operandValue); thisOpearand != mwNoPhOperandNames.end())
        return thisOpearand->second;
    return "UNKNOWN_INVALID";
}

std::string mUtils::getOperandValueTypeName(uint8_t payloadValueType)
{
    if (auto valType = mwPayloadValueTypeNames.find(payloadValueType); valType != mwPayloadValueTypeNames.end())
        return valType->second;
    return "UNKNOWN_INVALID";
}


std::string mUtils::getmwPyloadTypesControlledUnitName(uint8_t  payloadType) {

    if (auto typeCU = mwPyloadTypesControlledUnit.find(payloadType); typeCU != mwPyloadTypesControlledUnit.end())
        return typeCU->second;
    return "UNKNOWN_INVALID";

}
std::string mUtils::getmwPyloadTypesControllerName(uint8_t  payloadType) {

    if (auto typeCMD = mwPyloadTypesController.find(payloadType); typeCMD != mwPyloadTypesController.end())
        return typeCMD->second;
    return "UNKNOWN_INVALID";

}
*/

/// END OF OLD Payload Utils
/// ------------------------------------------------


double mUtils::toScreen(double val, double val_min, double val_scale, int margins){
    return (val - val_min) * val_scale + margins / 2;
}

void mUtils::DelayMs(int milliseconds) {
    wxMilliSleep(milliseconds);
}

void mUtils::DelayUs(int microseconds) {
    wxMicroSleep(microseconds);
}

std::string mUtils::toBinaryString(uint64_t valToConvert, int nrOfBits) {
	std::string binaryStr;
	for (int i = nrOfBits-1; i >= 0; --i) {
		binaryStr += (valToConvert & (static_cast<uint64_t>(1) << i)) ? '1' : '0';
	}
	return binaryStr;
}

wxColour mUtils::getColorByIndex(int index) {
    static std::vector<wxColour> colors = {
        mCol::RED_COL,			mCol::GREEN_COL,		mCol::BLUE_COL,				mCol::YELLOW_COL,			mCol::ORANGE_COL,
		mCol::PURPLE_COL,		mCol::CYAN_COL,			mCol::PINK_COL,				mCol::BROWN_COL,			mCol::TEAL_COL,
		mCol::OLIVE_COL,		mCol::MAGENTA_COL,		mCol::DARKGREEN_COL,		mCol::NAVY_COL,				mCol::GOLD_COL,
		mCol::LIGHTBLUE_COL,	mCol::INDIGO_COL,		mCol::CRIMSON_COL,			mCol::YELLOWGREEN_COL,		mCol::CHOCOLATE_COL,
		mCol::DEEPSKYBLUE_COL,	mCol::DEEPPINK_COL,		mCol::SEAGREEN_COL,			mCol::CORNFLOWERBLUE_COL,	mCol::ORCHID_COL,
		mCol::SLATEGRAY_COL,	mCol::SANDYBROWN_COL,	mCol::DARKSLATEGRAY_COL,	mCol::MEDIUMSLATEBLUE_COL,	mCol::MEDIUMVIOLETRED_COL
    };
    if (index < 0) {
        index = 0;
    }
    return colors[index % colors.size()];
}


wxImage  mUtils::LoadPngImageFromResource(int resID)
{
    // Find the resource
    HRSRC hRes = FindResource(NULL, MAKEINTRESOURCE(resID), RT_RCDATA);
    if (!hRes) return wxNullImage;

    // Load the resource
    HGLOBAL hData = LoadResource(NULL, hRes);
    if (!hData) return wxNullImage;

    DWORD size = SizeofResource(NULL, hRes);
    void* pData = LockResource(hData);
    if (!pData || size == 0) return wxNullImage;

    // Create a memory stream from it
    wxMemoryInputStream stream(pData, size);

    // Ensure wx knows about PNGs
    if (!wxImage::FindHandler(wxBITMAP_TYPE_PNG))
        wxImage::AddHandler(new wxPNGHandler);

    wxImage image(stream, wxBITMAP_TYPE_PNG);
    return image.IsOk() ? image : wxNullImage;
}

std::string mUtils::adaptNrToStr(int number) {
    double thisTempDbl = (double)number;
	std::vector<char> toReturn(32);
    std::sprintf(toReturn.data(), "%.2e", thisTempDbl);
    return toReturn.data();
}

std::string mUtils::adaptNrToStr(double number) {
    std::vector<char> toReturn(32);
    std::sprintf(toReturn.data(), "%.5e", number);
    return toReturn.data();
}

std::string mUtils::adaptNrToStr(float number) {
    std::vector<char> toReturn(32);
    std::sprintf(toReturn.data(), "%.5e", number);
    return toReturn.data();

}

std::string mUtils::adaptAxisNrToStr(int number) {
    double thisTempDbl = (double)number;
    std::vector<char> toReturn(32);
    if (abs(thisTempDbl) > 1000) {
        std::sprintf(toReturn.data(),"%.2e", thisTempDbl);
    }
    else if (abs(thisTempDbl) > 0.1) {
        std::sprintf(toReturn.data(), "%.2f", thisTempDbl);
    }
    else if (abs(thisTempDbl) < 0.0001) {
        std::sprintf(toReturn.data(), "%.2e", thisTempDbl);
    }
    else if (abs(thisTempDbl) < 0.01) {
        std::sprintf(toReturn.data(), "%.5f", thisTempDbl);
    }
    else {
        std::sprintf(toReturn.data(), "%.3f", thisTempDbl);
    }
    return toReturn.data();
}

bool mUtils::createDir(const std::string& dirName) {
    try {
        if (!std::filesystem::exists(dirName)) {
            if (std::filesystem::create_directory(dirName)) {
                return true;
            }
            else {
                return false;
            }
        }
        else {
            return true;
        }
    }
    catch (const std::filesystem::filesystem_error& e) {
		printRelease(std::string("Error creating directory: ") + e.what());
		return false;
    }
}

std::string mUtils::levelToString(almLvl level) {
    switch (level) {
    case almLvl::NONE:          return "NONE";
    case almLvl::LOW:           return "LOW";
    case almLvl::MID:           return "MID";
    case almLvl::HIGH:          return "HIGH";
    case almLvl::CRITIC:        return "CRITIC";
    case almLvl::CATASTROPHIC:  return "CATASTROPHIC";
    case almLvl::SKADOOSH:      return "SKADOOSH - Debug";
	case almLvl::_ERROR:        return "ERROR";
    default:            return "NONE";
    }
}

void mUtils::printDebug(const std::string& msg) {
	mdCout(msg);
	wxThreadEvent* event = new wxThreadEvent(mEvt::myEVT_THR_DBG_MSG_WPL);
    event->SetString(msg);
    wxQueueEvent(wxTheApp->GetTopWindow()->GetEventHandler(), event);
}

void mUtils::qCmdEvt(wxEventTypeTag<wxThreadEvent> eventType){
	wxThreadEvent* event = new wxThreadEvent(eventType);
    wxQueueEvent(wxTheApp->GetTopWindow()->GetEventHandler(), event);
}

void mUtils::qCmdEvt(wxEventTypeTag<wxThreadEvent> eventType, windowIDs::id thisID) {
	wxThreadEvent* event = new wxThreadEvent(eventType, thisID);
	wxQueueEvent(wxTheApp->GetTopWindow()->GetEventHandler(), event);
}

void mUtils::printRelease(const std::string& msg) {
	wxThreadEvent* event = new wxThreadEvent(mEvt::myEVT_THR_RLS_MSG_WPL);
    event->SetString(msg);
    wxQueueEvent(wxTheApp->GetTopWindow()->GetEventHandler(), event);
}

/**
* Returns the current time as a formatted string.
* @return wxString The formatted time string.
*/
std::string mUtils::timeString() {
    using namespace std::chrono;

    // Get current time as a time_point
    system_clock::time_point now = system_clock::now();

    // Convert to system time
    std::time_t now_time = system_clock::to_time_t(now);

    // Convert to string
    char buffer[100];
    std::strftime(buffer, sizeof(buffer), "%Y%m%d_%H%M%S", std::localtime(&now_time));

    return buffer;
}

// returns an extraction of date time in the format of DDhhmmssmss 
// - DD = day of month, 
// - hh = hours, 
// - mm = minutes, 
// - ss = seconds,  
// - mss = milliseconds) useful for file naming and other purposes where a compact time representation is needed
// but it is a uint64_t to avoid issues with string formatting and to be able to easily convert it to a string when needed,
// also it is not needed to be human readable as it is intended for file naming and other purposes where a compact time representation is needed
uint64_t mUtils::makeTimestampDDhhmmssmmm() {
	using namespace std::chrono;

	auto now = system_clock::now();
	auto ms = duration_cast<milliseconds>(now.time_since_epoch()) % 1000;

	std::time_t tt = system_clock::to_time_t(now);
	std::tm tm{};
	localtime_s(&tm, &tt);   // or localtime_s on Windows

	uint64_t timestamp = 0;
	timestamp += static_cast<uint64_t>(tm.tm_mday)	*	1'000'000'000ULL;	// DD
	timestamp += static_cast<uint64_t>(tm.tm_hour)	*	   10'000'000ULL;	// hh
	timestamp += static_cast<uint64_t>(tm.tm_min)	*		  100'000ULL;	// mm
	timestamp += static_cast<uint64_t>(tm.tm_sec)	*	        1'000ULL;	// ss
	timestamp += static_cast<uint64_t>(ms.count());							// milliseconds

	return timestamp;
}

/**
* Returns the current time as a formatted string in the format:
* DDhhmmssmss (DD = day of month, hh = hours, mm = minutes, ss = seconds, mss = milliseconds)
* @return wxString The formatted time string.
*/
std::string mUtils::dhmsmsString()
{
	using namespace std::chrono;

	// Get current time
	auto now = system_clock::now();

	// Split into seconds and milliseconds
	auto secs = time_point_cast<std::chrono::seconds>(now);
	auto ms = duration_cast<milliseconds>(now - secs).count();

	// Convert to calendar time
	std::time_t tt = system_clock::to_time_t(secs);
	std::tm localTm{};

#if defined(_WIN32)
	localtime_s(&localTm, &tt);
#else
	localtime_r(&tt, &localTm);
#endif

	// Format DD_hhmmss
	char buffer[32];
	std::strftime(buffer, sizeof(buffer), "%d%H%M%S", &localTm);

	// Append milliseconds
	std::ostringstream oss;
	oss << buffer << std::setw(3) << std::setfill('0') << ms;

	return oss.str();
}


/**
* Returns the current time as a formatted string.
* @return wxString The formatted time string.
*/
std::string mUtils::yearString() {
    using namespace std::chrono;

    // Get current time as a time_point
    system_clock::time_point now = system_clock::now();

    // Convert to system time
    std::time_t now_time = system_clock::to_time_t(now);

    // Convert to string
    char buffer[100];
    std::strftime(buffer, sizeof(buffer), "%Y", std::localtime(&now_time));

    return buffer;
}

void mUtils::mdCout(const std::string& msg) {
#ifdef _DEBUG
    std::cout << msg << std::endl;
#endif
}

std::string mUtils::adaptAxisNrToStr(double number) {
    double thisTempDbl = (double)number;
    std::vector<char> toReturn(32);
    if (abs(thisTempDbl) > 1000) {
        std::sprintf(toReturn.data(), "%.2e", thisTempDbl);
    }
    else if (abs(thisTempDbl) > 0.1) {
        std::sprintf(toReturn.data(), "%.2f", thisTempDbl);
    }
    else if (abs(thisTempDbl) < 0.0001) {
        std::sprintf(toReturn.data(), "%.2e", thisTempDbl);
    }
    else if (abs(thisTempDbl) < 0.01) {
        std::sprintf(toReturn.data(), "%.5f", thisTempDbl);
    }
    else {
        std::sprintf(toReturn.data(), "%.3f", thisTempDbl);
    }
    return toReturn.data();
}

std::string mUtils::adaptAxisNrToStr(float number) {
    double thisTempDbl = (double)number;
    std::vector<char> toReturn(32);
    if (abs(thisTempDbl) > 1000) {
        std::sprintf(toReturn.data(), "%.2e", thisTempDbl);
    }
    else if (abs(thisTempDbl) > 0.1) {
        std::sprintf(toReturn.data(), "%.2f", thisTempDbl);
    }
    else if (abs(thisTempDbl) < 0.0001) {
        std::sprintf(toReturn.data(), "%.2e", thisTempDbl);
    }
    else if (abs(thisTempDbl) < 0.01) {
        std::sprintf(toReturn.data(), "%.5f", thisTempDbl);
    }
    else {
        std::sprintf(toReturn.data(), "%.3f", thisTempDbl);
    }
    return toReturn.data();

}

// Converts an unsigned integer to a hexadecimal string with appropriate padding
// based on its size (1, 2, 4, or 8 bytes)

std::string mUtils::toHexString(uint64_t val) {
    int nrOfCharsForValInHex = 0;
	// Determine the number of hex characters based on the size of val since it can be 1,2,4,8 bytes
    if (val <= 0xFF) {
        nrOfCharsForValInHex = 2; // 1 byte
    }
    else if (val <= 0xFFFF) {
        nrOfCharsForValInHex = 4; // 2 bytes
    }
    else if (val <= 0xFFFFFFFF) {
        nrOfCharsForValInHex = 8; // 4 bytes
    }
    else {
        nrOfCharsForValInHex = 16; // 8 bytes
	}
    std::ostringstream oss;
    oss << std::hex << std::setw(nrOfCharsForValInHex) << std::setfill('0') << val;
	wxString toReturn = oss.str();
	//Convert string toReturn to uppercase
	toReturn = "h[" + toReturn.MakeUpper() + "] ";
    return toReturn.ToStdString();
}


// Converts an unsigned integer to a hexadecimal string with appropriate padding
// based on its size (1, 2, 4, or 8 bytes)

std::string mUtils::toHexString(uint64_t val, int minBits) {
	int nrOfCharsForValInHex = 0;
	if (val <= 0xFF) {
		nrOfCharsForValInHex = 2; // 1 byte
	}
	else if (val <= 0xFFFF) {
		nrOfCharsForValInHex = 4; // 2 bytes
	}
	else if (val <= 0xFFFFFFFF) {
		nrOfCharsForValInHex = 8; // 4 bytes
	}
	else {
		nrOfCharsForValInHex = 16; // 8 bytes
	}

	std::ostringstream oss;
	oss << std::hex << std::setw(nrOfCharsForValInHex) << std::setfill('0') << val;
	wxString toReturn = oss.str();
	//Convert string toReturn to uppercase
	toReturn = "h[" + toReturn.MakeUpper() + "] ";
	return toReturn.ToStdString();
}

// Converts an unsigned integer to a hexadecimal string with appropriate padding
// based on its size (1, 2, 4, or 8 bytes)

std::string mUtils::toPlainHexString(uint64_t val, int minBits) {
	int nrOfCharsForValInHex = 0;
	if (val <= 0xFF) {
		nrOfCharsForValInHex = 2; // 1 byte
	}
	else if (val <= 0xFFFF) {
		nrOfCharsForValInHex = 4; // 2 bytes
	}
	else if (val <= 0xFFFFFFFF) {
		nrOfCharsForValInHex = 8; // 4 bytes
	}
	else {
		nrOfCharsForValInHex = 16; // 8 bytes
	}


	std::ostringstream oss;
	oss << std::hex << std::setw(nrOfCharsForValInHex) << std::setfill('0') << val;
	wxString toReturn = oss.str();
	//Convert string toReturn to uppercase
	toReturn = toReturn.MakeUpper();
	mUtils::mdCout("Plain hex string: " + toReturn.ToStdString());
	return toReturn.ToStdString();
}



std::string mUtils::u8vec_to_HexString(const std::vector<uint8_t>& vec) {
    std::string toReturn;

    for (uint8_t byte : vec) {
        std::ostringstream oss;
		oss.clear();
        oss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(byte);
        wxString thisBytetoHexUpper = oss.str();
        //Convert string toReturn to uppercase
        thisBytetoHexUpper = "h[" + thisBytetoHexUpper.MakeUpper() + "] ";
        toReturn += thisBytetoHexUpper;
	}

	return toReturn;
}

bool mUtils::initialize_MW_OperandsVector() {
    
	if(_mwOperandsVectorInitialized)
		return _mwOperandsVectorInitialized;

	// Populates the static operands vector with predefined operand information
	if (&mwOperands_vec == nullptr) {
		mdCout("mUtils::initialize_MW_OperandsVector::mwOperands_vec is null, initializing a new vector.");
		mwOperands_vec = std::vector<operandInfo_struct>();
		_mwOperandsVectorInitialized = false;
	}
	if (mwOperands_vec.empty()) {
		// Temperature operand
		{
		mwOperands_vec.push_back(operandInfo_struct(
			mwOperands::mw_OPERAND_TEMPERATURE,				//	corresponding mwNoPhOperandsID	
			mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_FLOAT,	//	value type
			"Temperature",									//	name of the operand
			{0},											//	allowed IDs
			true,											//	has alarm
			true,											//	status enabled
			false,											//	is editable
			-1,												//	MIN value, -1 if not applicable
			-1,												//	MAX value, -1 if not applicable
			70));											//	trigger value, -1 if not applicable
		}

		// Forward Power operand
		{
		mwOperands_vec.push_back(operandInfo_struct(
			mwOperands::mw_OPERAND_FW_POWER,				//	corresponding mwNoPhOperandsID	
			mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_FLOAT,	//	value type
			"Forward Power",        						//	name of the operand
			{ 0 },         									//	allowed IDs
			true,   										//	has alarm
			true,   										//	status enabled
			false,      									//	is editable
			-1,     										//	MIN value, -1 if not applicable
			-1,     										//	MAX value, -1 if not applicable
			260)); 											//	trigger value, -1 if not applicable
		}

		// Reflected Power operand
		{
		mwOperands_vec.push_back(operandInfo_struct(
			mwOperands::mw_OPERAND_REFLECTED_POWER,			//	corresponding mwNoPhOperandsID	
			mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_FLOAT,	//	value type
			"Reflected Power",      						//	name of the operand
			{ 0 },         									//	allowed IDs
			true,   										//	has alarm
			true,   										//	status enabled
			false,      									//	is editable
			-1,     										//	MIN value, -1 if not applicable
			-1,     										//	MAX value, -1 if not applicable
			50));  											//	trigger value, -1 if not applicable
		}
		
		// Supply Voltage operand
		{
		mwOperands_vec.push_back(operandInfo_struct(
			mwOperands::mw_OPERAND_SUPPLY_VOLTAGE,			//	corresponding mwNoPhOperandsID	
			mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_FLOAT,	//	value type
			"Supply Voltage",								//	name of the operand
			{ 0 },											//	allowed IDs
			true,											//	has alarm
			true,											//	status enabled
			false,											//	is editable
			-1,												//	MIN value, -1 if not applicable
			-1,												//	MAX value, -1 if not applicable
			34));											//	trigger value, -1 if not applicable
		}
		
		// DC Current operand
		{
		mwOperands_vec.push_back(operandInfo_struct(
			mwOperands::mw_OPERAND_DC_CURRENT,				//	corresponding mwNoPhOperandsID	
			mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_FLOAT,	//	value type
			"DC Current",									//	name of the operand
			{ 0 },											//	allowed IDs
			true,											//	has alarm
			true,											//	status enabled
			false,											//	is editable
			-1,												//	MIN value, -1 if not applicable
			-1,												//	MAX value, -1 if not applicable
			20)); 											//	trigger value, -1 if not applicable
		}
		
		// PLL Lock Status operand
		{
		mwOperands_vec.push_back(operandInfo_struct(
			mwOperands::mw_OPERAND_PLL_LOCK_STATUS,			//	corresponding mwNoPhOperandsID	
			mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_BOOL,	//	value type
			"PLL Lock Status",								//	name of the operand
			{ 0 },											//	allowed IDs
			true,											//	has alarm
			true,											//	status enabled
			false,											//	is editable
			-1,												//	MIN value, -1 if not applicable
			-1,												//	MAX value, -1 if not applicable
			-1));											//	trigger value, -1 if not applicable
		}
		
		// Control Set operand
		{
		mwOperands_vec.push_back(operandInfo_struct(
			mwOperands::mw_OPERAND_NOPH_CONTROL_SET__PH_PWM,//	corresponding mwNoPhOperandsID	
			mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_INTEGER,//	value type
			"Control Set",									//	name of the operand
			{ 0,1 },											//	allowed IDs
			false,											//	has alarm
			false,											//	status enabled
			true,											//	is editable
			0,												//	MIN value, -1 if not applicable
			4095,											//	MAX value, -1 if not applicable
			-1));											//	trigger value, -1 if not applicable
		}
		
		// Frequency operand
		{
		mwOperands_vec.push_back(operandInfo_struct(
			mwOperands::mw_OPERAND_FREQUENCY,				//	corresponding mwNoPhOperandsID	
			mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_FLOAT,	//	value type
			"Frequency",									//	name of the operand
			{ 0 },											//	allowed IDs
			true,											//	has alarm
			true,											//	status enabled
			true,											//	is editable
			2400,											//	MIN value, -1 if not applicable
			2500,											//	MAX value, -1 if not applicable
			-1));											//	trigger value, -1 if not applicable
		}
		
		// Target Power operand
		{
		mwOperands_vec.push_back(operandInfo_struct(
			mwOperands::mw_OPERAND_TARGET_POWER,			//	corresponding mwNoPhOperandsID	
			mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_FLOAT,	//	value type
			"Target Power",									//	name of the operand
			{ 0 },											//	allowed IDs
			false,											//	has alarm
			false,											//	status enabled
			true,											//	is editable
			0,												//	MIN value, -1 if not applicable
			250,											//	MAX value, -1 if not applicable
			-1)); 											//	trigger value, -1 if not applicable
		}
		
		// Pulse Params operand
		{
		mwOperands_vec.push_back(operandInfo_struct(
			mwOperands::mw_OPERAND_PULSE_PARAMS_PHNO,		//	corresponding mwNoPhOperandsID	
			mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_INTEGER,//	value type
			"Pulse Params",									//	name of the operand
			{ 0,1,2,3 },										//	allowed IDs
			false,											//	has alarm
			false,											//	status enabled
			true,											//	is editable
			0,												//	MIN value, -1 if not applicable
			10000,											//	MAX value, -1 if not applicable
			-1)); 											//	trigger value, -1 if not applicable
		}
		
		// ON/OFF status operand
		{
		mwOperands_vec.push_back(operandInfo_struct(
			mwOperands::mw_OPERAND_ON_OFF,					//	corresponding mwNoPhOperandsID	
			mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_BOOL,	//	value type
			"ON/OFF status",								//	name of the operand
			{ 0 },											//	allowed IDs
			false,											//	has alarm
			true,											//	status enabled
			true,											//	is editable
			0,												//	MIN value, -1 if not applicable
			1,												//	MAX value, -1 if not applicable
			-1)); 											//	trigger value, -1 if not applicable
		}
		
		// Foldback Status operand
		{
		mwOperands_vec.push_back(operandInfo_struct(
			mwOperands::mw_OPERAND_FOLDBACK_STATUS_PHNO,	//	corresponding mwNoPhOperandsID	
			mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_BOOL,	//	value type
			"Foldback Status",								//	name of the operand
			{ 0 },											//	allowed IDs
			false,											//	has alarm
			true,											//	status enabled
			true,											//	is editable
			0,												//	MIN value, -1 if not applicable
			1,												//	MAX value, -1 if not applicable
			-1));											//	trigger value, -1 if not applicable
		}
		
		// Foldback Threshold operand
		{
		mwOperands_vec.push_back(operandInfo_struct(
			mwOperands::mw_OPERAND_FOLDBACK_THRESHOLD_PHNO,	//	corresponding mwNoPhOperandsID	
			mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_FLOAT,	//	value type
			"Foldback Threshold",							//	name of the operand
			{ 0 },											//	allowed IDs
			false,											//	has alarm
			false,											//	status enabled
			true,											//	is editable
			0,												//	MIN value, -1 if not applicable
			250,											//	MAX value, -1 if not applicable
			-1));											//	trigger value, -1 if not applicable
		}
		
		// Interlock Status operand
		{
		mwOperands_vec.push_back(operandInfo_struct(
			mwOperands::mw_OPERAND_INTERLOCK_STATUS_PHNO,	//	corresponding mwNoPhOperandsID	
			mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_BOOL,	//	value type
			"Interlock Status",								//	name of the operand
			{ 0 },											//	allowed IDs
			true,											//	has alarm
			true,											//	status enabled
			false,											//	is editable
			-1,												//	MIN value, -1 if not applicable
			-1,												//	MAX value, -1 if not applicable
			1));											//	trigger value, -1 if not applicable
		}
		
		// External Control operand
		{
		mwOperands_vec.push_back(operandInfo_struct(
			mwOperands::mw_OPERAND_EXTERNAL_CONTROL_PHNO,	//	corresponding mwNoPhOperandsID	
			mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_FLOAT,	//	value type
			"External Control",								//	name of the operand
			{ 0 },											//	allowed IDs
			true,											//	has alarm
			true,											//	status enabled
			false,											//	is editable
			-1,												//	MIN value, -1 if not applicable
			-1,												//	MAX value, -1 if not applicable
			4095));											//	trigger value, -1 if not applicable
		}
		
		// Version Info operand
		{
		mwOperands_vec.push_back(operandInfo_struct(
			mwOperands::mw_OPERAND_VERSION_INFO,			//	corresponding mwNoPhOperandsID	
			mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_STRING,	//	value type
			"Version Info",									//	name of the operand
			{ 0 },											//	allowed IDs
			false,											//	has alarm
			false,											//	status enabled
			false,											//	is editable
			-1,												//	MIN value, -1 if not applicable
			-1,												//	MAX value, -1 if not applicable
			-1));											//	trigger value, -1 if not applicable
		}
		
		// Status operand
		{
		mwOperands_vec.push_back(operandInfo_struct(
			mwOperands::mw_OPERAND_STATUS,					//	corresponding mwNoPhOperandsID	
			mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_ARRAY,	//	value type
			"Status",										//	name of the operand
			{ 0 },											//	allowed IDs
			false,											//	has alarm
			false,											//	status enabled
			false,											//	is editable
			-1,												//	MIN value, -1 if not applicable
			-1,												//	MAX value, -1 if not applicable
			-1));											//	trigger value, -1 if not applicable
		}
		_mwOperandsVectorInitialized = true;
	}
	return _mwOperandsVectorInitialized;
}



bool mUtils::initialize_MW_PH_Shifter_OperandsVector() {

	if (_mwPhaseShifterOperandsVectorInitialized)
		return _mwPhaseShifterOperandsVectorInitialized;

	// Populates the static operands vector with predefined operand information
	if (&mwPhShifterOperands_vec == nullptr) {
		mdCout("mUtils::initialize_MW_PH_Shifter_OperandsVector::mwPhShifterOperands_vec is null, initializing a new vector.");
		mwPhShifterOperands_vec = std::vector<phaseShifterOperandInfo_struct>();
		_mwPhaseShifterOperandsVectorInitialized = false;
	}
	if (mwPhShifterOperands_vec.empty()) {
		// mw_phsh_OPERAND_TEMPERATURE operand
		{
			mwPhShifterOperands_vec.push_back(phaseShifterOperandInfo_struct(
				mwPhShifterOperands::mw_phsh_OPERAND_TEMPERATURE,	//	corresponding  phase shifter operand ID			
				mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_FLOAT,		//	value type
				"Temperature",										//	name of the operand
				{ 0 },												//	allowed IDs
				true,												//	has alarm
				true,												//	status enabled
				false,												//	is editable
				-1,													//	MIN value, -1 if not applicable
				-1,													//	MAX value, -1 if not applicable
				60));												//	trigger value, -1 if not applicable
		}

		// mw_phsh_OPERAND_OSC_AMPLITUDE operand
		{
			mwPhShifterOperands_vec.push_back(phaseShifterOperandInfo_struct(
				mwPhShifterOperands::mw_phsh_OPERAND_OSC_AMPLITUDE,	//	corresponding  phase shifter operand ID			
				mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_INTEGER,	//	value type
				"Oscillator Amplitude",   							//	name of the operand
				{ 0, 1, 2 },    									//	allowed IDs
				false,   											//	has alarm
				false,   											//	status enabled
				true,      											//	is editable
				0,     												//	MIN value, -1 if not applicable
				20,     											//	MAX value, -1 if not applicable
				-1)); 												//	trigger value, -1 if not applicable
		}

		// mw_phsh_OPERAND_OSC_FREQUENCY operand
		{
			mwPhShifterOperands_vec.push_back(phaseShifterOperandInfo_struct(
				mwPhShifterOperands::mw_phsh_OPERAND_OSC_FREQUENCY,	//	corresponding  phase shifter operand ID			
				mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_FLOAT,		//	value type
				"Oscillator Frequency",      						//	name of the operand
				{ 0, 1, 2, 3 },         							//	allowed IDs
				false,   											//	has alarm
				true,   											//	status enabled
				true,      											//	is editable
				2400,     											//	MIN value, -1 if not applicable
				2500,     											//	MAX value, -1 if not applicable
				-1));  												//	trigger value, -1 if not applicable
		}

		// mw_phsh_OPERAND_OSC_PHASE operand
		{
			mwPhShifterOperands_vec.push_back(phaseShifterOperandInfo_struct(
				mwPhShifterOperands::mw_phsh_OPERAND_OSC_PHASE,		//	corresponding  phase shifter operand ID			
				mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_INTEGER,	//	value type
				"Oscillator Phase",									//	name of the operand
				{ 0, 1, 2 },										//	allowed IDs
				false,												//	has alarm
				true,												//	status enabled
				true,												//	is editable
				0,													//	MIN value, -1 if not applicable
				357,												//	MAX value, -1 if not applicable
				-1));												//	trigger value, -1 if not applicable
		}

		// mw_phsh_OPERAND_OSC_ON_OFF operand
		{
			mwPhShifterOperands_vec.push_back(phaseShifterOperandInfo_struct(
				mwPhShifterOperands::mw_phsh_OPERAND_OSC_ON_OFF,	//	corresponding  phase shifter operand ID			
				mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_BOOL,		//	value type
				"Oscillator ON/OFF",								//	name of the operand
				{ 0, 1, 2 },										//	allowed IDs
				false,												//	has alarm
				true,												//	status enabled
				true,												//	is editable
				0,													//	MIN value, -1 if not applicable
				1,													//	MAX value, -1 if not applicable
				-1)); 												//	trigger value, -1 if not applicable
		}

		// mw_phsh_OPERAND_OSC_PLL_STATUS operand
		{
			mwPhShifterOperands_vec.push_back(mUtils::phaseShifterOperandInfo_struct(
				mwPhShifterOperands::mw_phsh_OPERAND_OSC_PLL_STATUS,//	corresponding  phase shifter operand ID			
				mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_BOOL,		//	value type
				"PLL Lock Status",									//	name of the operand
				{ 0, 1, 2 },										//	allowed IDs
				true,												//	has alarm
				true,												//	status enabled
				false,												//	is editable
				-1,													//	MIN value, -1 if not applicable
				-1,													//	MAX value, -1 if not applicable
				1));												//	trigger value, -1 if not applicable
		}

		// mw_phsh_OPERAND_SYNC_MODE operand
		{
			mwPhShifterOperands_vec.push_back(phaseShifterOperandInfo_struct(
				mwPhShifterOperands::mw_phsh_OPERAND_SYNC_MODE,		//	corresponding  phase shifter operand ID			
				mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_BOOL,		//	value type
				"Sync Mode",										//	name of the operand
				{ 0 },												//	allowed IDs
				false,												//	has alarm
				true,												//	status enabled
				true,												//	is editable
				0,													//	MIN value, -1 if not applicable
				1,													//	MAX value, -1 if not applicable
				-1));												//	trigger value, -1 if not applicable
		}

		// mw_phsh_OPERAND_INTERLOCK operand
		{
			mwPhShifterOperands_vec.push_back(phaseShifterOperandInfo_struct(
				mwPhShifterOperands::mw_phsh_OPERAND_INTERLOCK,		//	corresponding  phase shifter operand ID			
				mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_BOOL,		//	value type
				"Interlock",										//	name of the operand
				{ 0 },												//	allowed IDs
				true,												//	has alarm
				true,												//	status enabled
				false,												//	is editable
				-1,													//	MIN value, -1 if not applicable
				-1,													//	MAX value, -1 if not applicable
				1));												//	trigger value, -1 if not applicable
		}

		// mw_phsh_OPERAND_ALARM operand
		{
			mwPhShifterOperands_vec.push_back(phaseShifterOperandInfo_struct(
				mwPhShifterOperands::mw_phsh_OPERAND_ALARM,			//	corresponding  phase shifter operand ID			
				mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_BOOL,		//	value type
				"Alarm",											//	name of the operand
				{ 0 },												//	allowed IDs
				false,												//	has alarm
				true,												//	status enabled
				true,												//	is editable
				0,													//	MIN value, -1 if not applicable
				1,													//	MAX value, -1 if not applicable
				-1)); 												//	trigger value, -1 if not applicable
		}

		// ON/OFF status operand
		{
			mwPhShifterOperands_vec.push_back(phaseShifterOperandInfo_struct(
				mwPhShifterOperands::mw_phsh_OPERAND_ON_OFF,		//	corresponding  phase shifter operand ID			
				mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_BOOL,		//	value type
				"ON/OFF status",									//	name of the operand
				{ 0 },												//	allowed IDs
				false,												//	has alarm
				true,												//	status enabled
				true,												//	is editable
				0,													//	MIN value, -1 if not applicable
				1,													//	MAX value, -1 if not applicable
				-1)); 												//	trigger value, -1 if not applicable
		}

		// Version Info operand
		{
			mwPhShifterOperands_vec.push_back(phaseShifterOperandInfo_struct(
				mwPhShifterOperands::mw_phsh_OPERAND_VERSION_INFO,	//	corresponding  phase shifter operand ID		
				mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_STRING,		//	value type
				"Version Info",										//	name of the operand
				{ 0 },												//	allowed IDs
				false,												//	has alarm
				false,												//	status enabled
				false,												//	is editable
				-1,													//	MIN value, -1 if not applicable
				-1,													//	MAX value, -1 if not applicable
				-1));												//	trigger value, -1 if not applicable
		}

		// Status operand
		{
			mwPhShifterOperands_vec.push_back(phaseShifterOperandInfo_struct(
				mwPhShifterOperands::mw_phsh_OPERAND_STATUS,		//	corresponding  phase shifter operand ID		
				mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_ARRAY,		//	value type
				"Status",											//	name of the operand
				{ 0 },												//	allowed IDs
				false,												//	has alarm
				false,												//	status enabled
				false,												//	is editable
				-1,													//	MIN value, -1 if not applicable
				-1,													//	MAX value, -1 if not applicable
				-1));												//	trigger value, -1 if not applicable
		}
		_mwPhaseShifterOperandsVectorInitialized = true;
	}
	return _mwPhaseShifterOperandsVectorInitialized;
}



std::string mUtils::payloadValueTypeToString(uint32_t payloadValue, mwPayloadValueTp payloadValueType) {
	switch (payloadValueType) {
	case mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_INTEGER: {
		return ("Integer: " + std::to_string(static_cast<int32_t>(payloadValue)));
	}
	case mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_FLOAT: {
		float mFl = std::bit_cast<float>(payloadValue);
		return ("Float: " + adaptNrToStr(mFl));
	}
	case mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_BOOL: {
		bool result = false;
		if ((payloadValue != (uint32_t)0x00)) {
			result = true;
		}
		if (result) {
			return ("Bool: true");
		}
		else {
			return ("Bool: false");
		}
	}
	case mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_STRING: {
		const unsigned char* p =
			reinterpret_cast<const unsigned char*>(&payloadValue);

		std::string out;
		out.reserve(4 * 6); // "[NULL]" is 6 chars worst-case

		for (int i = 0; i < 4; ++i) {
			if (p[i] == '\0') {
				out += "[NULL]";
			}
			else if (std::isprint(p[i])) {
				out += static_cast<char>(p[i]);
			}
			else {
				out += "[0x";
				out += "0123456789ABCDEF"[p[i] >> 4];
				out += "0123456789ABCDEF"[p[i] & 0xF];
				out += "]";
			}
		}

		return "String: " + out;
	}
	case mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_ARRAY: {
		return ("Array: " + mUtils::toBinaryString(payloadValue,32));
	}
	case mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_INVALID: {
		return "***INVALID_TYPE***";
	}
	default:
		return "---UNKNOWN_TYPE---";
	}
}
