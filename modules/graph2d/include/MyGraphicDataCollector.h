#pragma once

#include <vector>
#include <mutex>
#include <chrono>
#include <fstream>
#include <wx/graphics.h>
#include "mUtils.h"

class MyGraphicDataCollector {
	public:
		// Rule of 5
		MyGraphicDataCollector(const MyGraphicDataCollector&) = default;
		MyGraphicDataCollector& operator=(const MyGraphicDataCollector&) = default;
		MyGraphicDataCollector(MyGraphicDataCollector&&) noexcept = default;
		MyGraphicDataCollector& operator=(MyGraphicDataCollector&&) noexcept = default;
		~MyGraphicDataCollector() = default;

		MyGraphicDataCollector();
		MyGraphicDataCollector(wxString defName, wxString defUnits, wxColour defColor);
		// Add a new value; automatically timestamped

		mUtils::almLvl					addValue(double m_x, double m_y);
		mUtils::almLvl					addValue(double m_x, double m_y, std::chrono::time_point<std::chrono::system_clock> pointTime);
		void							clearAllData();
		void							orderDataByX(bool mutexAlreadyLocked);
		void							exportCSV(const wxString& filename);
		void							replaceValue(int indexToReplace, double newX, double newY);
		void							removeValue(int indexToRemove);
		void							importCSV(const wxString& filename);
		void							setNewDataAvailable(bool newData);
		void							setColor(wxColour color);
		void							setName(wxString name);
		bool							hasNewDataAvailable();
		void							setUnits(wxString units);
		void							setPrintable(bool toPrintOrNot);
		bool							activateAlarm(std::string alarmNameID);
		bool							deActivateAlarm(std::string alarmNameID);
		void							silenceAlarm();
		
		bool							isPrintable();
		wxColour						getColor();
		wxString						getName();
		wxString						getUnits();
		wxString						getLegendDescription();
		wxString						getStartTimeStr();
		wxString						getPointTimeByIndex(int index);
		wxString						getPointTimeByXValue(double x);
		std::vector<wxPoint2DDouble>	getAllData();
		std::vector<wxPoint2DDouble>	getDataXRange(double x_min, double x_max);
		std::vector<wxPoint2DDouble>	getDataYRange(double y_min, double y_max);
		std::vector<wxPoint2DDouble>	findValuesForX(double x_Value);
		std::vector<wxPoint2DDouble>	findValuesForY(double y_Value);
		int								getDataCount();
		int								getNrOfAlarms();
		mUtils::almLvl					getCurrentAlarmLevel();
		int								getAlarmsFired();
		std::vector<std::string>*		getAlarmsInformation();
		void							setCollectorAlarmsData(std::vector<mUtils::Alarm*>* ptrOfAlarms);
		void							clearAlarmsDataPointers();


	private:
		std::chrono::time_point<std::chrono::system_clock>					_startTime;
		std::vector<std::chrono::time_point<std::chrono::system_clock>>		pointsTime;
		std::vector<std::string>*		alarmsInformation = nullptr;
		std::vector<int>*				indexOfAlarms = nullptr;
		int								nrOfAttachedAlarms = 0;
		mUtils::almLvl					calculateAlarmStatus();
		int								alarmsFired = 0;
		std::unique_ptr<std::mutex>		mMutex;
		std::vector<wxPoint2DDouble>	Values;  // x = time in seconds, y = sensor value
		bool							newDataAvailable = false;
		wxColour						mColor = *wxRED;
		wxString						mName = "Def";
		wxString						mUnits = "";
		wxString						legendDescription = "";
		bool							toPrint = true;
		bool							isOnAlarm = false;
		mUtils::almLvl					currentAlarmLevel = mUtils::almLvl::NONE;
		mUtils::almLvl					highestLevel = mUtils::almLvl::NONE;
};