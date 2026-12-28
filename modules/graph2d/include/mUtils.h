#pragma once

#include <wx/wx.h>
#include <vector>
#include <string>
#include <cmath>
#include <format>
#include <sstream>
#include <iomanip>
#include <wx/colour.h>
#include <filesystem> 
#include <wx/mstream.h>
#include <wx/image.h>
#include <wx/bitmap.h>
#include <windows.h>
#include "Id.h"
#include <wx/event.h>  
#include <wx/thread.h>  


namespace mEvt
{

///-------------------------------------------------------------------------------------
/// wxCOMMAND EVENTS DECLARATION - Deprecated 
/// 	theese type of events can be emitted only within the main thread 
///		and are intended to be catched by the main thread only, 
///		they are used to update the GUI. For anything that involves events that cross
/// 	thread boundaries use the wxTHREAD EVENTS DECLARATION section below.
/// 	Propagation is done in a bubble manner, sender, then parent, then grandparent, etc. 
///		until the event is catched or it reaches the top level window, unless the event is
///		evt.Skip(false) or propagation is stopped.
///-------------------------------------------------------------------------------------

	/*
	
	// ALARMS EVENTS
		wxDECLARE_EVENT(myEVT_THR_ADD_ALARM,						wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_UPDATE_ALARMS,					wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_COLLECTOR_UPDATE_ALARMS_THREAD,	wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_ALARM_TRIGGERED,					wxThreadEvent);

	// GRAPHICS EVENTS												   
		wxDECLARE_EVENT(myEVT_THR_GRAPH_NEW_DATA_WPL,				wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_GRAPH_NEW_DATA,					wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_GRAPH_GUI_UPDATED,				wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_UPDATE_STATUSBAR_WPL,				wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_UPDATE_STATUSBAR,					wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_DBG_MSG_WPL,						wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_RLS_MSG_WPL,						wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_GENERAL_ALARM_WPL,				wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_GENERAL_ALARM,					wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_MOUSE_CLICKED,					wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_TH_DATACHECK_FINISHED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_TH_START_DATACHECK,				wxThreadEvent);

	// mwGeneratorsHandler EVENTS									   
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_ID_ASSIGNED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_ERROR_OCCURRED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_STATE_CHANGED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_CONNECTION_LOST,		wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_CONNECTION_RESTORED,	wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_DATA_UPDATED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_CONNECT,				wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_DISCONNECT,				wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_START_DATAUPDATE,		wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_STOP_DATAUPDATE,		wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_SEND_COMMAND,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_PROCESS_INCOMING_,		wxThreadEvent);

	// mwManager EVENTS												   
		wxDECLARE_EVENT(myEVT_THR_mwManager_ID_ASSIGNED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_ERROR_OCCURRED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_STATE_CHANGED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_CONNECTION_LOST,		wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_CONNECTION_RESTORED,	wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_DATA_UPDATED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_CONNECT,				wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_DISCONNECT,				wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_START_DATAUPDATE,		wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_STOP_DATAUPDATE,		wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_SEND_COMMAND,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_PROCESS_INCOMING_,		wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_COMMAND_OUT,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_COMMAND_IN,				wxThreadEvent);

	*/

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
		wxDECLARE_EVENT(myEVT_THR_ADD_ALARM,						wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_UPDATE_ALARMS,					wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_COLLECTOR_UPDATE_ALARMS_THREAD,	wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_ALARM_TRIGGERED,					wxThreadEvent);

	// GRAPHICS EVENTS												   
		wxDECLARE_EVENT(myEVT_THR_GRAPH_NEW_DATA_WPL,				wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_GRAPH_NEW_DATA,					wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_GRAPH_GUI_UPDATED,				wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_UPDATE_STATUSBAR_WPL,				wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_UPDATE_STATUSBAR,					wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_DBG_MSG_WPL,						wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_RLS_MSG_WPL,						wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_GENERAL_ALARM_WPL,				wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_GENERAL_ALARM,					wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_MOUSE_CLICKED,					wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_TH_DATACHECK_FINISHED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_TH_START_DATACHECK,				wxThreadEvent);

	// mwGeneratorsHandler EVENTS									   
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_ID_ASSIGNED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_ERROR_OCCURRED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_STATE_CHANGED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_CONNECTION_LOST,		wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_CONNECTION_RESTORED,	wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_DATA_UPDATED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_CONNECT,				wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_DISCONNECT,				wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_START_DATAUPDATE,		wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_STOP_DATAUPDATE,		wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_SEND_COMMAND,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwGensHnd_PROCESS_INCOMING_,		wxThreadEvent);

	// mwManager EVENTS												   
		wxDECLARE_EVENT(myEVT_THR_mwManager_ID_ASSIGNED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_ERROR_OCCURRED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_STATE_CHANGED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_CONNECTION_LOST,		wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_CONNECTION_RESTORED,	wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_DATA_UPDATED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_CONNECT,				wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_DISCONNECT,				wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_START_DATAUPDATE,		wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_STOP_DATAUPDATE,		wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_SEND_COMMAND,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_PROCESS_INCOMING_,		wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_COMMAND_OUT,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_mwManager_COMMAND_IN,				wxThreadEvent);

	// SERIAL COMMUNICATION THREAD EVENTS
		wxDECLARE_EVENT(myEVT_THR_SER_START,						wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_SER_STOP,							wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_SER_STARTED,						wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_SER_STOPPED,						wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_SER_GENERIC_WPL,					wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_SER_SEND_WPL,						wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_SER_RECEIVED_WPL,					wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_SER_INCOMING_OK,					wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_SER_OUTGOING_OK,					wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_SER_RX,							wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_SER_TX,							wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_SER_INCOMING_ERROR,				wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_SER_OUTGOING_ERROR,				wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_SER_CONNECTION_OPENED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_SER_CONNECTION_CLOSED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_SER_CONNECTION_RESTORED,			wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_SER_CONNECTION_ERROR,				wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_SER_OPEN_ERROR,					wxThreadEvent);
		wxDECLARE_EVENT(myEVT_THR_SER_CLOSE_ERROR,					wxThreadEvent);
						 
}

namespace mCol{
	
/// Colors
	static	wxColour   RED_COL				= wxColour(255,		0,		0);
	static	wxColour   GREEN_COL			= wxColour(0,		255,	0);
	static	wxColour   BLUE_COL				= wxColour(0,		0,		255);
	static	wxColour   YELLOW_COL			= wxColour(255,		255,	0);
	static	wxColour   ORANGE_COL			= wxColour(255,		165,	0);
	static	wxColour   PURPLE_COL			= wxColour(128,		0,		128);
	static	wxColour   CYAN_COL				= wxColour(0,		255,	255);
	static	wxColour   PINK_COL				= wxColour(255,		192,	203);
	static	wxColour   BROWN_COL			= wxColour(165,		42,		42);
	static	wxColour   TEAL_COL				= wxColour(0,		128,	128);
	static	wxColour   OLIVE_COL			= wxColour(128,		128,	0);
	static	wxColour   MAGENTA_COL			= wxColour(255,		0,		255);
	static	wxColour   DARKGREEN_COL		= wxColour(0,		128,	0);
	static	wxColour   NAVY_COL				= wxColour(0,		0,		128);
	static	wxColour   GOLD_COL				= wxColour(255,		215,	0);
	static	wxColour   LIGHTBLUE_COL		= wxColour(173,		216,	230);
	static	wxColour   INDIGO_COL			= wxColour(75,		0,		130);
	static	wxColour   CRIMSON_COL			= wxColour(220,		20,		60);
	static	wxColour   YELLOWGREEN_COL		= wxColour(154,		205,	50);
	static	wxColour   CHOCOLATE_COL		= wxColour(210,		105,	30);
	static	wxColour   DEEPSKYBLUE_COL		= wxColour(0,		191,	255);
	static	wxColour   DEEPPINK_COL			= wxColour(255,		20,		147);
	static	wxColour   SEAGREEN_COL			= wxColour(46,		139,	87);
	static	wxColour   CORNFLOWERBLUE_COL	= wxColour(100,		149,	237);
	static	wxColour   ORCHID_COL			= wxColour(218,		112,	214);
	static	wxColour   SLATEGRAY_COL		= wxColour(112,		128,	144);
	static	wxColour   SANDYBROWN_COL		= wxColour(244,		164,	96);
	static	wxColour   DARKSLATEGRAY_COL	= wxColour(47,		79,		79);
	static	wxColour   MEDIUMSLATEBLUE_COL	= wxColour(123,		104,	238);
	static	wxColour   MEDIUMVIOLETRED_COL	= wxColour(199,		21,		133);

}

class mUtils
{
	public:
		mUtils();
		
		/*
			Insert here all NON static members needed for variables for the mUtils Objects
		*/

		/**
		*  Part that is needed for mwGeneratorsHandler and mwCommands classes
		*/
			/// <summary>
			/// Operand is part of the payload and is identified from bit 9 to bit 15
			/// Reminder that payload is 48 bits long composed by:
			/// 0 to 2 -> type (3 bits) thatt can be:
			///     - GET
			///     - SET
			///     - RESET
			/// 
			/// 3 to 5 -> Options combination of 3 bits that can select what kind of 
			///           information of the operand is involded with the command that can be:
			///     - VALUE
			///     - TUNE
			///     - MAX
			///     - MIN
			///     - ALARM
			///     - TRIGGER
			/// 
			/// 6 to 8 -> ID contains the identification value of a speciific operand that can have multiple IDs
			///         e.g. different temperature have the same operand but different ID
			/// 
			/// 9 to 15 -> OPERAND (7 bits) that identify the specific parameter involved in the command
			/// 
			/// 16 to 47 -> VALUE (32 bits) that contains the actual value to be set or get
			/// 
			/// </summary> 

			///----------------------------------------------------------
			/// Section mwPayloads OPERANDS ENUMERATION
			///----------------------------------------------------------				
				
				/// -------------------------------------------
				/// TYPES in PAYLOAD 
				/// -------------------------------------------


					/// Instead  of using different functions for each map it is better to have one function
					/// for a generic unordered map of strrings that takes as input the map and the value to search	
					std::string getStringFromVector(uint8_t indexToearch, std::unordered_map<uint8_t, std::string> mapToSearch);

					/// --------------Controller side----------
					/// TYPES of PAYLOAD enum FOR MICROWAVE REACTORS 
					enum mwTypesOut {
						mw_PAYLOAD_TYPE_GET        = 0b000,
						mw_PAYLOAD_TYPE_SET        = 0b001,
						mw_PAYLOAD_TYPE_RESET      = 0b010,
						mw_PAYLOAD_TYPE_INVALID    = 0b111111111,
					};
					/// Map to get type names from their IDs
					static const std::unordered_map<uint8_t, std::string> mwTypesOutName;
					/// get type name from its ID
					static std::string getTypesOutName(uint8_t typeValue);

					/// ----------Controlled unit side----------
					/// TYPES of PAYLOAD enum FOR MICROWAVE REACTORS
					enum mwTypesIn {
						mw_PAYLOAD_TYPE_RESET_REPLY              = 0b000,
						mw_PAYLOAD_TYPE_READ_REPLY               = 0b001,
						mw_PAYLOAD_TYPE_WRITE_REPLY              = 0b010,
						mw_PAYLOAD_TYPE_CRC_ERROR_REPLY          = 0b011,
						mw_PAYLOAD_TYPE_TYPE_ERROR_REPLY         = 0b100,
						mw_PAYLOAD_TYPE_ID_ERROR_REPLY           = 0b101,
						mw_PAYLOAD_TYPE_OPERAND_ERROR_REPLY      = 0b110,
						mw_PAYLOAD_TYPE_VALUE_SET_ERROR_REPLY    = 0b111,
						mw_PAYLOAD_TYPE_INVALID_REPLY			 = 0b111111111,
					};
					/// Map to get type names from their IDs
					static const std::unordered_map<uint8_t, std::string> mwTypesInName;
					/// get type name from its ID
					static std::string getTypesInName(uint8_t typeValue);


				/// -------------------------------------------
				/// OPTIONS in PAYLOAD 
				/// -------------------------------------------
				
					/*  Extracted comments from MW Protocol doc:
					/// Op1: Must be 1 in the master message. Can be 0 in the Slave reply if and operand VALUE with 
					/// alarm defined is read by the Master.
					///	Op2 - 3: The combination of these bits identifies the VALUE of the operand(00), the correction
					///	TUNE(01), the MIN threshold of alarm(01), the MAX threshold of alarm(11).If a read of and
					///	operand with alarm defined is done by the master, Op2 will become the ALARM status and
					///	OP3 will become the TRIGGER status.
					///
					/// Part of the reset command states the following about options:
					///
					/// If a MAX or MIN are defined for an operand, and if the VALUE of the operand exceeds one of these limits, 
					/// an ALARM rises with a TRIGGER. The ALARM flag returns to the default value (FALSE) if the VALUE returns 
					///	in the acceptable range. However, the TRIGGER flag will remain TRUE until a reset command 
					///	arrives. For a reset command, the Options field and the Value field must be empty (all zeros). 
					*/

					/*
					*   Options rules:
					*   it is a combination of 3 bits. The MSB is called op1, the middle bit op2 and the LSB op3
					*   op1 must be 1 in the master message and can be 0 in the slave response if an operand value with alarm is READ by the master
					*   op2 and op3 are combined to form 4 options:
					*       - 00 = VALUE
					*       - 01 = TUNE
					*       - 10 = MIN Threshold alarm
					*       - 11 = MAX Threshold alarm
					*   if a READ of an operand with alarm is performed by the master then op2 will become the ALARM option and op3 will be the TRIGGER option
					*  | op1  |  op2   | op3   ||  Master   |   Slave  |
					*  |-----------------------------------------------|
					*  |  0   |   0    |   0   || has no 0  |     y    |
					*  |  0   |   0    |   1   || has no 0  |     y    |
					*  |  0   |   1    |   0   || has no 0  | not valid|
					*  |  0   |   1    |   1   || has no 0  |     y    |
					*  |  1   |   0    |   0   ||    y      |     y    |
					*  |  1   |   0    |   1   ||    y      |     y    |
					*  |  1   |   1    |   0   ||    y      |     y    |
					*  |  1   |   1    |   1   ||    y      |     y    |
					*  |-----------------------------------------------|
					*  |                Interpretation:                |
					*  |  0   | Alarm  | Trigg || has no 0  |     y    |
					*  |  0   | Alarm  | Trigg || has no 0  |     y    |
					*  |  0   | Alarm  | Trigg || has no 0  | not valid|
					*  |  0   | Alarm  | Trigg || has no 0  |     y    |
					*  |  1   |      VALUE     ||    y      |     y    |
					*  |  1   |      TUNE      ||    y      |     y    |
					*  |  1   |       MIN      ||    y      |     y    |
					*  |  1   |       MAX      ||    y      |     y    |
					*/

					/// --------------Controller side----------
					/// OPTIONS ENUMERATION FOR MICROWAVE REACTORS - Controller side
					enum mwOptionsOut {
						mw_OPTION_OUT_VALUE     = 0b00000100,
						mw_OPTION_OUT_TUNE      = 0b00000101,
						mw_OPTION_OUT_MAX       = 0b00000110,
						mw_OPTION_OUT_MIN       = 0b00000111,
						mw_OPTION_OUT_INVALID   = 0b11111111,
					};
					/// Map to get option names from their IDs
					static const std::unordered_map<uint8_t, std::string> mwOptionsOutName;
					/// get option name from its ID
					static std::string getOptionsOutName(uint8_t optionValue);

					/// ----------Controlled unit side----------
					/// OPTIONS ENUMERATION FOR MICROWAVE REACTORS - Controlled Unit side
					enum mwOptionsIn {
						mw_OPTION_IN_N_ALM_N_TRG			= 0b00000000,
						mw_OPTION_IN_N_ALM_Y_TRG			= 0b00000001,
						mw_OPTION_IN_Y_ALM_N_TRG_INVALID	= 0b00000010,
						mw_OPTION_IN_Y_ALM_Y_TRG			= 0b00000011,
						mw_OPTION_IN_VALUE					= 0b00000100,
						mw_OPTION_IN_TUNE					= 0b00000101,
						mw_OPTION_IN_MIN					= 0b00000110,
						mw_OPTION_IN_MAX					= 0b00000111,
						mw_OPTION_IN_INVALID				= 0b11111111,
					};
					/// Map to get option names from their IDs
					static const std::unordered_map<uint8_t, std::string> mwOptionsInName;
					/// get option name from its ID
					static std::string getOptionsInName(uint8_t optionValue);


				/// -------------------------------------------
				/// OPERANDS in PAYLOAD 
				/// -------------------------------------------
					/// -------------------------------------------
					/// OPERANDS ENUMERATION FOR MICROWAVE REACTORS
					/// Operands for microwave reactors with or without phase control
																	//  | type of  |  Allowed  |  Has   | is Status | READ or |   MIN   |  MAX   |  ALARM  |  Is valid for  |
					enum mwOperands {								//  | operand  |    IDs    | Alarm  |  ENABLED  |  WRITE  |   VAL   |  VAL   | TRIGGER | Phase shifter  |
																	//  |----------|-----------|--------|-----------|---------|---------|--------|---------|----------------|
						mw_OPERAND_TEMPERATURE				= 0x01, //  |  Float   |  only 0   |   Y    |    Y      |   Read  |   --	|   --   |    70   |       Y        |
						mw_OPERAND_FW_POWER					= 0x02, //  |  Float   |  only 0   |   Y    |    Y      |   Read  |   --	|   --   |   260   |       Y        |
						mw_OPERAND_REFLECTED_POWER			= 0x03, //  |  Float   |  only 0   |   Y    |    Y      |   Read  |   --	|   --   |    50   |       Y        |
						mw_OPERAND_SUPPLY_VOLTAGE			= 0x04, //  |  Float   |  only 0   |   Y    |    Y      |   Read  |   --	|   --   |    34   |       Y        |
						mw_OPERAND_DC_CURRENT				= 0x05, //  |  Float   |  only 0   |   Y    |    Y      |   Read  |   --	|   --   |    20   |       Y        |
						mw_OPERAND_PLL_LOCK_STATUS			= 0x06, //  |  Bool    |  only 0   |   Y    |    Y      |   Read  |   --	|   --   |    --   |       Y        |
						mw_OPERAND_NOPH_CONTROL_SET__PH_PWM = 0x07, //  |  Integer |  0 or 1   |   N    |    Y      |   R/W   |    0    |  4095  |    --   | Y - Different  |
						mw_OPERAND_FREQUENCY				= 0x08, //  |  Float   |  only 0   |   Y    |    Y      |   R/W   |   2400  |  2500  |    --   |       Y        |
						mw_OPERAND_TARGET_POWER				= 0x09, //  |  Float   |  only 0   |   N    |    N      |   R/W   |    0    |   500  |    --   |      No        |
						mw_OPERAND_PULSE_PARAMS_PHNO    	= 0x0A, //  |  Integer |  0 <-> 3  |   N    |    N      |   R/W   |    0	| 10000  |    --   |       Y        |
						mw_OPERAND_ON_OFF					= 0x0B, //  |  Bool    |  only 0   |   N    |    Y      |   R/W   |    0    |   1    |    --   |       Y        |
						mw_OPERAND_FOLDBACK_STATUS_PHNO		= 0x0C, //  |  Bool    |  only 0   |   N    |    Y      |   R/W   |    0    |   1    |    --   |      No        |
						mw_OPERAND_FOLDBACK_THRESHOLD_PHNO	= 0x0D, //  |  Float   |  only 0   |   N    |    N      |   R/W   |    0    |  250   |    --   |      No        |
						mw_OPERAND_INTERLOCK_STATUS_PHNO	= 0x0E, //  |  Bool    |  only 0   |   Y    |    Y      |   Read  |   --	|   --   |    --   |      No        |
						mw_OPERAND_EXTERNAL_CONTROL_PHNO	= 0x0F, //  |  Float   |  only 0   |   Y    |    Y      |   Read  |   --	|   --   |   4095  |      No        |
						mw_OPERAND_VERSION_INFO				= 0x15, //  |  String  |  only 0   |   N    |    N      |   Read  |   --	|   --   |    --   |       Y        |
						mw_OPERAND_STATUS					= 0x16, //  |  Array   |  only 0   |   N    |    N      |   Read  |   --	|   --   |    --   |       Y        |
						mw_OPERAND_INVALID					= 0xFF, //  |  N/A     |   N/A     |   N    |    N      |   N/A   |   N/A   |  N/A   |   N/A   |       N        | Here for invalid operand
					};
					/// Map to get operand names from their IDs
					static const std::unordered_map<uint8_t, std::string> mwOperandsName;
					/// Get operand name from its ID
					static std::string getOperandsName(uint8_t operandValue);

					/// -------------------------------------------
					/// OPERANDS ENUMERATION FOR MICROWAVE PHASE SHIFTER
					/// Operands for phase control
																			//  | type of  |  Allowed  |  Has   | is Status | READ or |   MIN   |  MAX   |  ALARM  |  Is valid for  |
					enum mwPhShifterOperands {								//  | operand  |    IDs    | Alarm  |  ENABLED  |  WRITE  |   VAL   |  VAL   | TRIGGER | Phase shifter  |
																			//  |----------|-----------|--------|-----------|---------|---------|--------|---------|----------------|
						mw_phsh_OPERAND_TEMPERATURE					= 0x01, //  |  Float   |  only 0   |   Y    |    Y      |   Read  |   --	|   --   |    60   |       Y        |
						mw_phsh_OPERAND_OSC_AMPLITUDE				= 0x03, //  |  Integer |  0 to 2   |   N    |    N      |   R/W   |    0	|   20   |    --   |       Y        |
						mw_phsh_OPERAND_OSC_FREQUENCY				= 0x04, //  |  Float   |  0 to 3   |   N    |    Y      |   R/W   |   2400  |  2500  |    --   |       Y        |
						mw_phsh_OPERAND_OSC_PHASE					= 0x05, //  |  Integer |  0 to 2   |   N    |    Y      |   R/W   |    0    |   357  |    --   |       Y        |
						mw_phsh_OPERAND_OSC_ON_OFF					= 0x06, //  |  Bool    |  0 to 2   |   N    |    Y      |   R/W   |    0	|   1    |    --   |       Y        |
						mw_phsh_OPERAND_OSC_PLL_STATUS				= 0x07, //  |  Bool    |  0 to 2   |   Y    |    Y      |   Read  |   --	|   --   |    --   |       Y        |
						mw_phsh_OPERAND_SYNC_MODE					= 0x08, //  |  Bool    |  only 0   |   N    |    Y      |   R/W   |    0    |   1    |    --   | Y - Different  |
						mw_phsh_OPERAND_INTERLOCK					= 0x09, //  |  Bool    |  only 0   |   Y    |    Y      |   Read  |   --	|   --   |    --   |       Y        |
						mw_phsh_OPERAND_ALARM						= 0x0A, //  |  Bool    |  only 0   |   N    |    Y      |   R/W   |    0    |   1    |    --   |      No        |
						mw_phsh_OPERAND_ON_OFF						= 0x0B, //  |  Bool    |  only 0   |   N    |    Y      |   R/W   |    0    |   1    |    --   |       Y        |
						mw_phsh_OPERAND_VERSION_INFO				= 0x15, //  |  String  |  only 0   |   N    |    N      |   Read  |   --	|   --   |    --   |       Y        |
						mw_phsh_OPERAND_STATUS						= 0x16, //  |  Array   |  only 0   |   N    |    N      |   Read  |   --	|   --   |    --   |       Y        |
						mw_phsh_OPERAND_INVALID						= 0xFF, //  |  N/A     |   N/A     |   N/A  |    N/A    |   N/A   |   N/A   |  N/A   |   N/A   |       N/A      | Here for invalid operand
					};
					/// Map to get operand names from their IDs
					static const std::unordered_map<uint8_t, std::string> mwPhShifterOperandsName;
					/// Get operand name from its ID
					static std::string getPhShifterOperandsName(uint8_t operandValue);


				/// ------------------------------------------
				/// THE TYPE OF THE VALUE IN THE PAYLOAD - ENUMERATION
				/// ------------------------------------------
					enum mwPayloadValueTp {
						mw_PAYLOAD_VALUE_TYPE_FLOAT       = 0x00,
						mw_PAYLOAD_VALUE_TYPE_BOOL        = 0x01,
						mw_PAYLOAD_VALUE_TYPE_INTEGER     = 0x02,
						mw_PAYLOAD_VALUE_TYPE_STRING      = 0x03,
						mw_PAYLOAD_VALUE_TYPE_ARRAY       = 0x04,
						mw_PAYLOAD_VALUE_TYPE_INVALID     = 0xFF,
					};
					/// Map to get operand names from their IDs
					static const std::unordered_map<uint8_t, std::string> mwPayloadValueTpNames;
					/// get operand name from its ID
					static std::string getPayloadValueTpName(uint8_t payloadValueType);


				/// -------------------------------------------
				/// ACK / NACK in PAYLOAD 
				/// -------------------------------------------
					enum mwPayloadACK_NACK {
						mw_PAYLOAD_NACK = 0x00,
						mw_PAYLOAD_ACK = 0x01,
					};

				/// -------------------------------------------
				/// enum for bit order in PAYLOAD MSB or LSB
				/// -------------------------------------------
					enum mwPayloadBitOrder {
						mw_PAYLOAD_LSB_TYPE_0_1_2		= 0x00,
						mw_PAYLOAD_MSB_TYPE_45_46_47	= 0x01,
					};

					static mwPayloadBitOrder globalPayloadBitOrder;

				/// -------------------------------------------
				/// ERROR CODE for PAYLOAD it has 48 bits all set to 1
					static uint64_t mw_PAYLOAD_INVALID_ERROR;

				///--------------------------------------------
				/// maximum command that can be queued
					static const uint8_t mw_MAX_COMMANDS_QUEUED ;
				
			/// END of section mwPayloads OPERANDS ENUMERATION
			///----------------------------------------------------------
			
			/// ---------------------------------------------------------
			/// Command globals
				enum mwCommandDirection {
					mw_COMMAND_IN		= 0x01,
					mw_COMMAND_OUT		= 0x02,
					mw_COMMAND_NOTSET	= 0xFF,
				};
				
	/// STRUCTURE TO HOLD OPERAND INFORMATION
			struct phaseShifterOperandInfo_struct {
				phaseShifterOperandInfo_struct(mwPhShifterOperands nOperand, mwPayloadValueTp nValueType,
					std::string nOperandName, std::vector<uint8_t> nAllowedIDs, bool nHasAlarm,
					bool nIsStatusEnabled, bool nCanWrite, int nMinValue, int nMaxValue,
					int nAlarmTriggerValue) { //, std::any nCurrentValue) {  -- Won't be used, see comment below
					mOperand = nOperand;
					mPayloadValueType = nValueType;
					mOperandName = nOperandName;
					mAllowedIDs = nAllowedIDs;
					mHasAlarm = nHasAlarm;
					mIsStatusEnabled = nIsStatusEnabled;
					mCanWrite = nCanWrite;
					mMinValue = nMinValue;
					mMaxValue = nMaxValue;
					mAlarmTriggerValue = nAlarmTriggerValue;
					//mCurrentValue        = nCurrentValue; -- Won't be used, see comment below
				}

				phaseShifterOperandInfo_struct() {
					mOperand			= mwPhShifterOperands::mw_phsh_OPERAND_INVALID;
					mPayloadValueType	= mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_INVALID; // 0x00 = float , 0x01 = bool,
					mOperandName		= "";
					mAllowedIDs			= {};
					mHasAlarm			= false;
					mIsStatusEnabled	= false;
					mCanWrite			= false;
					mMinValue			= -1; // -1 if not applicable
					mMaxValue			= -1; // -1 if not applicable
					mAlarmTriggerValue	= -1; // -1 if not applicable
					// mCurrentValue        = std::any(); // can hold any type of value depending on the operand type -- Won't be used, see comment below
				}
				/* Won't be used, see comment below
				void setCurrentValue(std::any newValue) {
					mCurrentValue = newValue;
				}

				std::any getCurrentValue() const {
					return mCurrentValue;
				}
				*/

				// Getters and setters methods 

				// Returns the operand enumeration value in form of mwOperands
				mwPhShifterOperands  getOperand() const {
					return mOperand;
				}

				// Returns the payload value type enumeration value in form of mwPayloadValueTp
				mwPayloadValueTp getPayloadValueTp() const {
					return mPayloadValueType;
				}

				// Returns the operand name as string
				std::string getOperandName() const {
					return mOperandName;
				}

				// Returns the allowed IDs as vector of uint8_t
				std::vector<uint8_t> getAllowedIDs() const {
					return mAllowedIDs;
				}

				// Returns if the operand has alarm capability
				bool hasAlarm() const {
					return mHasAlarm;
				}

				// Returns if the status is enabled for the operand
				bool isStatusEnabled() const {
					return mIsStatusEnabled;
				}

				// Returns if the operand can be written to
				bool canWrite() const {
					return mCanWrite;
				}

				// Returns the minimum value for the operand
				int getMinValue() const {
					return mMinValue;
				}

				// Returns the maximum value for the operand
				int getMaxValue() const {
					return mMaxValue;
				}

				// Returns the alarm trigger value for the operand
				int getAlarmTriggerValue() const {
					return mAlarmTriggerValue;
				}

				mwPhShifterOperands		mOperand = mwPhShifterOperands::mw_phsh_OPERAND_INVALID;
				mwPayloadValueTp		mPayloadValueType = mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_INVALID; // 0x00 = float , 0x01 = bool, 0x02 = Integer, 0x03 = string, 0x04 = array
				std::string             mOperandName = "";
				std::vector<uint8_t>    mAllowedIDs = {};
				bool                    mHasAlarm = false;
				bool					mIsStatusEnabled = false;
				bool                    mCanWrite = false;
				int                     mMinValue = -1; // -1 if not applicable
				int                     mMaxValue = -1; // -1 if not applicable
				int					    mAlarmTriggerValue = -1; // -1 if not applicable
				//std::any 			    mCurrentValue       = std::any(); // can hold any type of value depending on the operand type -- Actually i won't use it because 
																			// the vector will hold only the info and the current value will be stored in mwGeneratorsHandler class
			};



			/// STRUCTURE TO HOLD OPERAND INFORMATION
			struct operandInfo_struct {
				operandInfo_struct(mwOperands nOperand, mwPayloadValueTp nValueType,
					std::string nOperandName, std::vector<uint8_t> nAllowedIDs, bool nHasAlarm,
					bool nIsStatusEnabled, bool nCanWrite, int nMinValue, int nMaxValue,
					int nAlarmTriggerValue) { //, std::any nCurrentValue) {  -- Won't be used, see comment below
					mOperand = nOperand;
					mPayloadValueType = nValueType;
					mOperandName = nOperandName;
					mAllowedIDs = nAllowedIDs;
					mHasAlarm = nHasAlarm;
					mIsStatusEnabled = nIsStatusEnabled;
					mCanWrite = nCanWrite;
					mMinValue = nMinValue;
					mMaxValue = nMaxValue;
					mAlarmTriggerValue = nAlarmTriggerValue;
					//mCurrentValue        = nCurrentValue; -- Won't be used, see comment below
				}

				operandInfo_struct() {
					mOperand			= mwOperands::mw_OPERAND_INVALID;
					mPayloadValueType	= mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_INVALID; // 0x00 = float , 0x01 = bool,
					mOperandName		= "";
					mAllowedIDs			= {};
					mHasAlarm			= false;
					mIsStatusEnabled	= false;
					mCanWrite			= false;
					mMinValue			= -1; // -1 if not applicable
					mMaxValue			= -1; // -1 if not applicable
					mAlarmTriggerValue	= -1; // -1 if not applicable
					// mCurrentValue        = std::any(); // can hold any type of value depending on the operand type -- Won't be used, see comment below
				}
				/* Won't be used, see comment below
				void setCurrentValue(std::any newValue) {
					mCurrentValue = newValue;
				}

				std::any getCurrentValue() const {
					return mCurrentValue;
				}
				*/

				// Getters and setters methods 

				// Returns the operand enumeration value in form of mwOperands
				mwOperands  getOperand() const {
					return mOperand;
				}

				// Returns the payload value type enumeration value in form of mwPayloadValueTp
				mwPayloadValueTp getPayloadValueTp() const {
					return mPayloadValueType;
				}

				// Returns the operand name as string
				std::string getOperandName() const {
					return mOperandName;
				}

				// Returns the allowed IDs as vector of uint8_t
				std::vector<uint8_t> getAllowedIDs() const {
					return mAllowedIDs;
				}

				// Returns if the operand has alarm capability
				bool hasAlarm() const {
					return mHasAlarm;
				}

				// Returns if the status is enabled for the operand
				bool isStatusEnabled() const {
					return mIsStatusEnabled;
				}

				// Returns if the operand can be written to
				bool canWrite() const {
					return mCanWrite;
				}

				// Returns the minimum value for the operand
				int getMinValue() const {
					return mMinValue;
				}

				// Returns the maximum value for the operand
				int getMaxValue() const {
					return mMaxValue;
				}

				// Returns the alarm trigger value for the operand
				int getAlarmTriggerValue() const {
					return mAlarmTriggerValue;
				}

				mwOperands				mOperand = mwOperands::mw_OPERAND_INVALID;
				mwPayloadValueTp		mPayloadValueType = mwPayloadValueTp::mw_PAYLOAD_VALUE_TYPE_INVALID; // 0x00 = float , 0x01 = bool, 0x02 = Integer, 0x03 = string, 0x04 = array
				std::string             mOperandName = "";
				std::vector<uint8_t>    mAllowedIDs = {};
				bool                    mHasAlarm = false;
				bool					mIsStatusEnabled = false;
				bool                    mCanWrite = false;
				int                     mMinValue = -1; // -1 if not applicable
				int                     mMaxValue = -1; // -1 if not applicable
				int					    mAlarmTriggerValue = -1; // -1 if not applicable
				//std::any 			    mCurrentValue       = std::any(); // can hold any type of value depending on the operand type -- Actually i won't use it because 
																			// the vector will hold only the info and the current value will be stored in mwGeneratorsHandler class
			};



			static std::vector<operandInfo_struct> mwOperands_vec;
			static std::vector<phaseShifterOperandInfo_struct> mwPhShifterOperands_vec;

			/// Function to initialize the static vector with operand info
			static bool initialize_MW_OperandsVector();
			/// Function to initialize the static vector with operand info for phase shifter
			static bool initialize_MW_PH_Shifter_OperandsVector();

			/// ---------------------------------------------------------
			/// OLD ENUMERATIONS
			/// ---------------------------------------------------------

				/// OPERANDS ENUMERATION FOR MICROWAVE REACTORS WITHOUT PHASE CONTROL
				/* 
				/// Operands for microwave reactors with no phase control
																//  | type of  |  Allowed  |  Has   | is Status | READ or |   MIN   |  MAX   |  ALARM  |
				enum mwNoPhOperandsID {                         //  | operand  |    IDs    | Alarm  |  ENABLED  |  WRITE  |   VAL   |  VAL   | TRIGGER |
																//  |----------|-----------|--------|-----------|---------|---------|--------|---------|
					mwNoPhOPERAND_TEMPERATURE           = 0x01, //  |  Float   |  only 0   |   Y    |    Y      |   Read  |   --	|   --   |    70   |
					mwNoPhOPERAND_FW_POWER              = 0x02, //  |  Float   |  only 0   |   Y    |    Y      |   Read  |   --	|   --   |   260   |
					mwNoPhOPERAND_REFLECTED_POWER       = 0x03, //  |  Float   |  only 0   |   Y    |    Y      |   Read  |   --	|   --   |    50   |
					mwNoPhOPERAND_SUPPLY_VOLTAGE        = 0x04, //  |  Float   |  only 0   |   Y    |    Y      |   Read  |   --	|   --   |    34   |
					mwNoPhOPERAND_DC_CURRENT            = 0x05, //  |  Float   |  only 0   |   Y    |    Y      |   Read  |   --	|   --   |    20   |
					mwNoPhOPERAND_PLL_LOCK_STATUS       = 0x06, //  |  Bool    |  only 0   |   Y    |    Y      |   Read  |   --	|   --   |    --   |
					mwNoPhOPERAND_CONTROL_SET           = 0x07, //  |  Integer |  0 or 1   |   N    |    Y      |   R/W   |    0    |  4095  |    --   |
					mwNoPhOPERAND_FREQUENCY             = 0x08, //  |  Float   |  only 0   |   Y    |    Y      |   R/W   |   2400  |  2500  |    --   |
					mwNoPhOPERAND_TARGET_POWER          = 0x09, //  |  Float   |  only 0   |   N    |    N      |   R/W   |    0    |   250  |    --   |
					mwNoPhOPERAND_PULSE_PARAMS          = 0x0A, //  |  Integer |  0 <-> 3  |   N    |    N      |   R/W   |    0	| 10000  |    --   |
					mwNoPhOPERAND_ON_OFF                = 0x0B, //  |  Bool    |  only 0   |   N    |    Y      |   R/W   |    0    |   1    |    --   |
					mwNoPhOPERAND_FOLDBACK_STATUS       = 0x0C, //  |  Bool    |  only 0   |   N    |    Y      |   R/W   |    0    |   1    |    --   |
					mwNoPhOPERAND_FOLDBACK_THRESHOLD    = 0x0D, //  |  Float   |  only 0   |   N    |    N      |   R/W   |    0    |  250   |    --   |
					mwNoPhOPERAND_INTERLOCK_STATUS      = 0x0E, //  |  Bool    |  only 0   |   Y    |    Y      |   Read  |   --	|   --   |    --   |
					mwNoPhOPERAND_EXTERNAL_CONTROL      = 0x0F, //  |  Float   |  only 0   |   Y    |    Y      |   Read  |   --	|   --   |   4095  |
					mwNoPhOPERAND_VERSION_INFO          = 0x15, //  |  String  |  only 0   |   N    |    N      |   Read  |   --	|   --   |    --   |
					mwNoPhOPERAND_STATUS                = 0x16, //  |  Array   |  only 0   |   N    |    N      |   Read  |   --	|   --   |    --   |
					mwNoPhOPERAND_INVALID               = 0xFF,
				};
				/// Map to get operand names from their IDs
				const std::unordered_map<uint8_t, std::string> mwNoPhOperandNames = {
					{0x01,		"TEMPERATURE"},
					{0x02,		"FW_POWER"},
					{0x03,		"REFLECTED_POWER"},
					{0x04,		"SUPPLY_VOLTAGE"},
					{0x05,		"DC_CURRENT"},
					{0x06,		"PLL_LOCK_STATUS"},
					{0x07,		"CONTROL_SET"},
					{0x08,		"FREQUENCY"},
					{0x09,		"TARGET_POWER"},
					{0x0A,		"PULSE_PARAMS"},
					{0x0B,		"ON_OFF"},
					{0x0C,		"FOLDBACK_STATUS"},
					{0x0D,		"FOLDBACK_THRESHOLD"},
					{0x0E,		"INTERLOCK_STATUS"},
					{0x0F,		"EXTERNAL_CONTROL"},
					{0x15,		"VERSION_INFO"},
					{0x16,		"STATUS"},
					{0xFF,		"INVALID"},
				};
				std::string getNoPhOperandName(uint8_t operandValue);
				*/

				/// OPERANDS ENUMERATION FOR MICROWAVE REACTORS WITH PHASE CONTROL
				/*
				/// operands for microwave reactors with phase control
				enum mwPhOperandsID {
					mwPhOPERAND_TEMPERATURE                 = 0x01,
					mwPhOPERAND_FW_POWER                    = 0x02,
					mwPhOPERAND_REFLECTED_POWER             = 0x03,
					mwPhOPERAND_SUPPLY_VOLTAGE              = 0x04,
					mwPhOPERAND_DC_CURRENT                  = 0x05,
					mwPhOPERAND_PLL_LOCK_STATUS             = 0x06,
					mwPhOPERAND_PWM                         = 0x07,
					mwPhOPERAND_FREQUENCY                   = 0x08,
					mwPhOPERAND_TARGET_POWER                = 0x09,
					mwPhOPERAND_ON_OFF                      = 0x0B,
					mwPhOPERAND_VERSION_INFO                = 0x15,
					mwPhOPERAND_STATUS                      = 0x16,
					mwPhOPERAND_INVALID						= 0xFF,
				};
				/// Map to get operand names from their IDs
				const std::unordered_map<uint8_t, std::string> mwPhOperandNames = {
					{0x01, "TEMPERATURE"},
					{0x02, "FW_POWER"},
					{0x03, "REFLECTED_POWER"},
					{0x04, "SUPPLY_VOLTAGE"},
					{0x05, "DC_CURRENT"},
					{0x06, "PLL_LOCK_STATUS"},
					{0x07, "PWM"},
					{0x08, "FREQUENCY"},
					{0x09, "TARGET_POWER"},
					{0x0B, "ON_OFF"},
					{0x15, "VERSION_INFO"},
					{0x16, "STATUS"},
					{0xFF, "INVALID"},
				};
				std::string getPhOperandName(uint8_t operandValue);
				*/

				// PAYLOAD TYPES ENUMERATION
				/*
				enum mwPayloadTypesControlledUnit {
					mwPAYLOAD_TYPE_RESET_REPLY_CU           = 0b000,
					mwPAYLOAD_TYPE_READ_REPLY_CU			= 0b001,
					mwPAYLOAD_TYPE_WRITE_REPLY_CU			= 0b010,
					mwPAYLOAD_TYPE_CRC_ERROR_REPLY_CU		= 0b011,
					mwPAYLOAD_TYPE_TYPE_ERROR_REPLY_CU		= 0b100,
					mwPAYLOAD_TYPE_ID_ERROR_REPLY_CU		= 0b101,
					mwPAYLOAD_TYPE_OPERAND_ERROR_REPLY_CU	= 0b110,
					mwPAYLOAD_TYPE_VALUE_SET_ERROR_REPLY_CU = 0b111,
				};
				/// Map to get operand names from their IDs
				const std::unordered_map<uint8_t, std::string> mwPyloadTypesControlledUnit = {
					{0b000, "mwPAYLOAD_TYPE_RESET_REPLY"},
					{0b001, "mwPAYLOAD_TYPE_READ_REPLY"},
					{0b010, "mwPAYLOAD_TYPE_WRITE_REPLY"},
					{0b011, "mwPAYLOAD_TYPE_CRC_ERROR_REPLY"},
					{0b100, "mwPAYLOAD_TYPE_TYPE_ERROR_REPLY"},
					{0b101, "mwPAYLOAD_TYPE_ID_ERROR_REPLY"},
					{0b110, "mwPAYLOAD_TYPE_OPERAND_ERROR_REPLY"},
					{0b111, "mwPAYLOAD_TYPE_VALUE_SET_ERROR_REPLY"},
				};
				std::string getmwPyloadTypesControlledUnitName(uint8_t payloadType);
				*/

				// PAYLOAD TYPES ENUMERATION
				/*
				enum mwPayloadTypesController {
					mwPAYLOAD_TYPE_RESET                    = 0b000,
					mwPAYLOAD_TYPE_READ                     = 0b001,
					mwPAYLOAD_TYPE_WRITE                    = 0b010,
				};
				/// Map to get operand names from their IDs
				const std::unordered_map<uint8_t, std::string> mwPyloadTypesController = {
					{0b000, "mwPAYLOAD_TYPE_RESET_REPLY"},
					{0b001, "mwPAYLOAD_TYPE_READ_REPLY"},
					{0b010, "mwPAYLOAD_TYPE_WRITE_REPLY"},
				};
				std::string getmwPyloadTypesControllerName(uint8_t payloadType);
				*/

				/// OPTIONS ENUMERATION FOR MICROWAVE REACTORS
				/*
				enum mwPayloadOptionsSlave {
					mwPAYLOAD_OPTION_SLAVE_VALUE = 0b000,
					mwPAYLOAD_OPTION_SLAVE_TUNE = 0x001,
					mwPAYLOAD_OPTION_SLAVE_MIN = 0x001,
					mwPAYLOAD_OPTION_SLAVE_MAX = 0x011,
				};
				*/

				/// OPTIONS ENUMERATION FOR MICROWAVE REACTORS
				/*
				enum mwPayloadOptionsMaster {
					mwPAYLOAD_OPTION_MASTER_VALUE = 0b100,
					mwPAYLOAD_OPTION_MASTER_TUNE = 0x101,
					mwPAYLOAD_OPTION_MASTER_MIN = 0x110,
					mwPAYLOAD_OPTION_MASTER_MAX = 0x111,
				};
				*/

			/// ---------------------------------------------------------
			/// END of OLD ENUMERATIONS
			/// ---------------------------------------------------------

			
			/// -------------------------------------------
			/// SERIAL COMMUNICATION ERROR CODES ENUMERATIONS
			/// -------------------------------------------
			enum mwCommErrorCodes
			{
				SER_COM_NO_ERROR = 0x00,
				SER_COM_RESET_FAILED_ERROR,
				SER_COM_WRITE_FAILED_ERROR,
				SER_COM_CRC_ERROR,
				SER_COM_TYPE_ERROR,
				SER_COM_ID_ERROR,
				SER_COM_OPEARND_ERROR,
				SER_COM_VALUE_SET_ERROR,
				SER_COM_TIMEOUT_ERROR,
				SER_COM_UNKNOWN_ERROR,
			};

			/// -------------------------------------------
			/// HANDLER ERROR CODES ENUMERATIONS
			/// -------------------------------------------
			enum mwDeviceErrorCodes
			{
				MW_NO_ERROR = 0x00,
				MW_SERIAL_ERROR,
				MW_TIMEOUT_ERROR,
				MW_SERIAL_TIMEOUTS_ERROR,
				MW_NOT_CONFIGURED_ERROR,
				MW_CONNECTION_ERROR,
				MW_ID_NOT_SET_ERROR,
				MW_UNKNOWN_ERROR,
				MW_BUSY_ERROR,
				MW_INVALID_COMMAND_ERROR,
			};

			/// -------------------------------------------
			/// HANDLER STATES ENUMERATIONS
			/// -------------------------------------------
			enum mwDevHNDLErrorCodes
			{
				MW_STATE_CONNECTED_IDLE = 0x00,
				MW_STATE_CONNECTED_BUSY,
				MW_STATE_DISCONNECTED,
				MW_STATE_ERROR_STATE,
			};

		/**
		* End of mwGeneratorsHandler and mwCommands related part
		*/

		enum class almLvl {
			NONE = 0,			///< No alarm
			LOW,				///< Informational or soft warning
			MID,				///< Moderate condition, user should check
			HIGH,				///< Critical issue requiring immediate attention
			CRITIC,				///< Failure, system compromised but still running
			CATASTROPHIC,		///< Emergency shutdown level
			SKADOOSH,			///< (Debug) Beyond catastrophic, unrecoverable state
			_ERROR = -1			///< Error state
		};

		static std::string levelToString(almLvl level);

		struct Alarm {

			Alarm() : nameID(""), minVal(0), maxVal(0), type(2), action(-1), setsCount(0), duration(0), onTime(0), 
					status(false), isBlocking(false), alarmLevel(almLvl::NONE), graphName(""), graphIndex(-2) {}
			Alarm(const std::string& _nameID, 
								int _minVal, 
								int _maxVal, 
								int _type, 
								int _action, 
								int _duration, 
								int _onTime, 
								bool _status,
								bool _isBlocking,
								almLvl _alarmLevel,
								std::string _graphName,
								int _graphIndex) : 
				nameID(_nameID),	minVal(_minVal),
				maxVal(_maxVal),	setsCount(0),
				type(_type),		status(_status),
				action(_action),	duration(_duration),
				onTime(_onTime), isBlocking(_isBlocking),
				alarmLevel(_alarmLevel), graphName(_graphName){
			}

			std::string toString() const {
				std::ostringstream oss;
				oss << "Alarm["
					<< "nameID: " << nameID << ", "
					<< "min: " << minVal << ", "
					<< "max: " << maxVal << ", "
					<< "Counts: " << setsCount << ", "
					<< "type: " << (type ? "UP" : "DOWN") << ", "
					<< "status: " << (status ? "ON" : "OFF") << ", "
					<< "action: " << action << ", "
					<< "duration: " << duration << ", "
					<< "Blocking?: " << (isBlocking ? "YES" : "NO") << ", "
					<< "onTime: " << onTime << ","
					<< "Level: " << levelToString(alarmLevel)
					<< "graphName: " << graphName
					<< wxString::Format("graphIndex: %02d", graphIndex)
					<< "]";
				return oss.str();
			}

			//getters and setters can be added here if needed
			void reset() {
				nameID = "Resetted";
				minVal = 0;
				maxVal = 0;
				setsCount = 0;
				type = true;
				status = false;
				action = -1;
				duration = 0;
				onTime = 0;
				isBlocking = false;
				alarmLevel = almLvl::NONE;

			}
			void setNameID(const std::string& newNameID) {
				nameID = newNameID;
			}
			void setMinVal(int newMinVal) {
				minVal = newMinVal;
			}
			void setMaxVal(int newMaxVal) {
				maxVal = newMaxVal;
			}
			void setType(int newType) {
				type = newType;
			}
			void setStatus(bool newStatus) {
				status = newStatus;
			}
			Alarm operator++() {
				Alarm temp = *this;  // copy current state
				setsCount++;
				return temp;         // return old state
			}
			void incrementSetsCount() {
				setsCount++;
			}
			void setCounts(int nrOfSets) {
				setsCount = nrOfSets;
			}
			void setAction(int newAction) {
				action = newAction;
			}
			void setDuration(int newDuration) {
				duration = newDuration;
			}
			void setOnTime(int newOnTime) {
				onTime = newOnTime;
			}
			void setBlcoking(bool newBlocking) {
				isBlocking = newBlocking;
			}
			void setAlarmLevel(almLvl newLevel) {
				alarmLevel = newLevel;
			}
			void setGraphName(std::string newGraphName) {
				graphName = newGraphName;
			}
			void setGraphIndex(int newGraphIndex) {
				graphIndex = newGraphIndex;
			}


			std::string getNameID() const {
				return nameID;
			}
			int getMinVal() const {
				return minVal;
			}
			int getMaxVal() const {
				return maxVal;
			}
			int getSetsCount() const {
				return setsCount;
			}
			int getType() const {
				return type;
			}
			bool getStatus() const {
				return status;
			}
			int getAction() const {
				return action;
			}
			int getDuration() const {
				return duration;
			}
			int getOnTime() const {
				return onTime;
			}
			bool getBlocking() const {
				return isBlocking;
			}
			almLvl getAlarmLevel() {
				return alarmLevel;
			}
			std::string getAlarmGraphName() {
				return graphName;
			}
			int getGraphIndex() const {
				return graphIndex;
			}


			private:
				int				type = 2;					///< 2 = Power Reflection 1 = Increase, 0 = Decrease, 
				int				action = -1;				///< Action to perform when alarm triggers: 0 = sound, 1 = GUI flash, 2 = both
				bool			isBlocking = false;			///< Reserved for future use
				almLvl			alarmLevel = almLvl::NONE;	///< Level of the alarm
				std::string		nameID = "";				///< Alarm name/ID
				int				minVal = 0;					///< Minimum value
				int				maxVal = 0;					///< Maximum value
				int				duration = 0;				///< Duration for which the alarm condition must hold
				int				onTime= 0;					///< Time for which the alarm will be on if it emits sound
				bool			status = true;				///< true = active, false = inactive
				int				setsCount = 0;				///< Number of times alarm was set
				std::string		graphName = "";				///< Name of the graph to which is connected
				int				graphIndex = -2;			///< Index of the graph to which is connected (-2) not set, (-1) all graphs, (0+) specific graph
		};

		static std::vector<std::string>*	alarmsFiredInfo;			///< Vector of strings containing information about fired alarms
		static std::vector<bool>*			alarmsFiredInfo_printed ;	///< Vector of strings containing information about fired alarms
		static int 							alarmsFired;				///< Number of alarms fired since application started

		enum ledStates { Off, Green, Red, Yellow, Blue, Orange, Brown };

		/// <summary>
		/// < enum drawPointsStyle for future use, not implemented yet >
		/// </summary>
		enum drawPointsStyle { default_style, char_x, char_o, char_equal, char_minus, char_plus, char_greater, char_lower };
		// Define the static alarms pointer
		static std::vector<Alarm*>* alarms;             ///< Vector of alarms.

		/// Utility static methods

		// method to adapt a number to string with fixed number of decimals
		static std::string				adaptNrToStr(int number);
		// method to adapt a number to string with fixed number of decimals
		static std::string				adaptNrToStr(double number);
		// method to adapt a number to string with fixed number of decimals
		static std::string				adaptNrToStr(float number);
		// method to adapt axis number to string with fixed number of decimals
		static std::string				adaptAxisNrToStr(int number);
		// method to adapt axis number to string with fixed number of decimals
		static std::string				adaptAxisNrToStr(double number);
		// method to adapt axis number to string with fixed number of decimals
		static std::string				adaptAxisNrToStr(float number);
		// method to create a directory, returns true if successful or already exists
		static bool						createDir(const std::string& dirName);
		// method to create a delay in milliseconds
		static void						DelayMs(int milliseconds);
		// method to create a delay in microseconds
		static void						DelayUs(int microseconds);
		// method to convert a screen coordinate to a value
		static double					toScreen(double val, double val_min, double val_scale, int margins);
		// method to convert a value to a screen coordinate
		static wxImage					LoadPngImageFromResource(int resourceID);
		// method to print debug message to log
		static void						printDebug(const std::string& msg);
		// method to print release message to log
		static void						printRelease(const std::string& msg);
		// method to get current date as string formatted as YYYYMMDD_HHMMSS
		static std::string				timeString();

		// returns an extraction of date time in the format of DDhhmmssmss 
		// - DD = day of month, 
		// - hh = hours, 
		// - mm = minutes, 
		// - ss = seconds,  
		// - mss = milliseconds) useful for file naming and other purposes where a compact time representation is needed
		// but it is a uint64_t to avoid issues with string formatting and to be able to easily convert it to a string when needed,
		// also it is not needed to be human readable as it is intended for file naming and other purposes where a compact time representation is needed
		static uint64_t					makeTimestampDDhhmmssmmm();

		/**
		* Returns the current time as a formatted string in the format:
		* DD_hhmmssmss (DD = day of month, hh = hours, mm = minutes, ss = seconds, ms = milliseconds)
		* @return wxString The formatted time string.
		*/
		static std::string				dhmsmsString();
		// method to get current year as string
		static std::string				yearString();
		// method to queue a command event
		static void						qCmdEvt(wxEventTypeTag<wxThreadEvent> eventType);
		// method to queue a command event for a specific window ID
		static void						qCmdEvt(wxEventTypeTag<wxThreadEvent> eventType, windowIDs::id thisID);
		// method to get a color by its index
		static wxColour					getColorByIndex(int index);

		/// method to convert a number into a binary string representation
		static std::string				toBinaryString(uint64_t valToConvert, int nrOfBits);

		// Converts an unsigned integer to a hexadecimal string with appropriate padding
		// based on its size (1, 2, 4, or 8 bytes)
		static std::string				toHexString(uint64_t val);

		// Converts an unsigned integer to a hexadecimal string with a specified minimum bit length
		// if the size is less then minBits, it will be padded with leading zeros
		// if the size is more than minBits, it will use the appropriate size thus max 64 bits
		static std::string				toHexString(uint64_t val, int minBits);
		// Converts an unsigned integer to a hexadecimal string with a specified minimum bit length
		// if the size is less then minBits, it will be padded with leading zeros
		// if the size is more than minBits, it will use the appropriate size thus max 64 bits
		static std::string				toPlainHexString(uint64_t val, int minBits);

		// Converts a vector of uint8_t to a hexadecimal string representation
		// e.g., {0x1A, 0x2B, 0x3C} -> "x1Ax2Bx3C"
		static std::string 				u8vec_to_HexString(const std::vector<uint8_t>& vector);

		/// Simple console output for debugging purposes
		/// only works in console applications and debug mode
		static void                     mdCout(const std::string& msg);

		/// method to convert the payload value type to string based on mwPayloadValueTp enum
		/// it will be in the format:
		/// "(actual value converted to readable format) [TYPE]" e.g.:
		/// - "23.5 [FLOAT]" - float format uses IEEE 754 32-bit representation MSB is sign bit, exponent next 8 bits, mantissa last 23 bits
		///					 - e.g., for value 25.3: 0x41C9999A
		/// - "TRUE [BOOL]"
		/// - "12345 [INTEGER]"
		/// - "Hello World [STRING]"
		/// - "[ARRAY]"
		static std::string				payloadValueTypeToString(uint32_t payloadValue, mwPayloadValueTp payloadValueType);

	private:
		static bool						_mwOperandsVectorInitialized;
		static bool						_mwPhaseShifterOperandsVectorInitialized;
};
