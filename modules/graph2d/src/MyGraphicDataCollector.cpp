#include "MyGraphicDataCollector.h"


MyGraphicDataCollector::MyGraphicDataCollector(wxString defName, wxString defUnits, wxColour defColor) {
	// Initialize any necessary members here
	alarmsFired = false;
	mColor = defColor;
	_startTime = std::chrono::system_clock::now();
	mName = defName;
	mUnits = defUnits;
	legendDescription = mName + " (" + mUnits + ")";
	toPrint = true; 
	mMutex = std::make_unique<std::mutex>();
	alarmsInformation = new std::vector<std::string>();
	indexOfAlarms = new std::vector<int>();
	nrOfAttachedAlarms = 0;
	highestLevel = mUtils::almLvl::NONE;
}


MyGraphicDataCollector::MyGraphicDataCollector() {
	// Initialize any necessary members here
	alarmsFired = false;
	mColor = *wxRED;
	_startTime = std::chrono::system_clock::now();
	mName = "Default Name";
	mUnits = "Default Units";
	legendDescription = mName + " (" + mUnits + ")";
	toPrint = true;
	mMutex = std::make_unique<std::mutex>();
	alarmsInformation = new std::vector<std::string>();
	indexOfAlarms = new std::vector<int>();
	nrOfAttachedAlarms = 0;
	highestLevel = mUtils::almLvl::NONE;
}

std::vector<wxPoint2DDouble> MyGraphicDataCollector::getAllData() {
	std::lock_guard<std::mutex> lock(*mMutex);
	return Values;
}

std::vector<wxPoint2DDouble> MyGraphicDataCollector::getDataXRange(double x_min, double x_max) {
	std::lock_guard<std::mutex> lock(*mMutex);
	std::vector<wxPoint2DDouble> result;
	for (const wxPoint2DDouble& point : Values) {
		if (point.m_x >= x_min && point.m_x <= x_max) {
			result.push_back(point);
		}
	}
	return result;
}

std::vector<wxPoint2DDouble> MyGraphicDataCollector::getDataYRange(double y_min, double y_max) {
	std::lock_guard<std::mutex> lock(*mMutex);
	std::vector<wxPoint2DDouble> result;
	for (const wxPoint2DDouble& point : Values) {
		if (point.m_y >= y_min && point.m_y <= y_max) {
			result.push_back(point);
		}
	}
	return result;
}

std::vector <wxPoint2DDouble> MyGraphicDataCollector::findValuesForX(double x_Value) {
	std::lock_guard<std::mutex> lock(*mMutex);
	std::vector<wxPoint2DDouble> result;
	for (const wxPoint2DDouble& point : Values) {
		if (point.m_x == x_Value) {
			result.push_back(point);
		}
	}
	return result;
}

std::vector <wxPoint2DDouble> MyGraphicDataCollector::findValuesForY(double y_Value) {
	std::lock_guard<std::mutex> lock(*mMutex);
	std::vector<wxPoint2DDouble> result;
	for (const wxPoint2DDouble& point : Values) {
		if (point.m_y == y_Value) {
			result.push_back(point);
		}
	}
	return result;
}

int MyGraphicDataCollector::getDataCount() {
	std::lock_guard<std::mutex> lock(*mMutex);
	return Values.size();
}

mUtils::almLvl MyGraphicDataCollector::addValue(double m_x, double m_y) {
	mUtils::almLvl toReturnAlarmLevel = mUtils::almLvl::NONE;
	std::unique_lock<std::mutex> lock(*mMutex, std::try_to_lock);

	if (lock.owns_lock()) {
		Values.push_back(wxPoint2DDouble(m_x, m_y));
		auto currentTime = std::chrono::system_clock::now();
		pointsTime.push_back(currentTime);
		orderDataByX(true);
		newDataAvailable = true;

		return calculateAlarmStatus();
	}
	else {
		return mUtils::almLvl::_ERROR;
	}
}

mUtils::almLvl MyGraphicDataCollector::addValue(double m_x, double m_y, std::chrono::time_point<std::chrono::system_clock> pointTime) {
	std::unique_lock<std::mutex> lock(*mMutex, std::try_to_lock);

	if (lock.owns_lock()) {
		Values.push_back(wxPoint2DDouble(m_x, m_y));
		pointsTime.push_back(pointTime);
		orderDataByX(true);
		newDataAvailable = true;
		return calculateAlarmStatus();
	}
	else {
		return mUtils::almLvl::_ERROR;
	}
}


int MyGraphicDataCollector::getNrOfAlarms() {
	return nrOfAttachedAlarms;
}

void MyGraphicDataCollector::setCollectorAlarmsData(std::vector<mUtils::Alarm*>* ptrOfAlarms) {
	clearAlarmsDataPointers();
	int forCycles = 0;
	if(ptrOfAlarms == nullptr){
		mUtils::printRelease("setCollectorAlarmsData: ptrOfAlarms is nullptr.");
		return;
	}
	for (auto& alarm : *ptrOfAlarms) {
		if (alarm->getAlarmGraphName().find(mName.ToStdString()) != std::string::npos || alarm->getGraphIndex() == -1) { // -1 means all graphs
			nrOfAttachedAlarms++;
			indexOfAlarms->push_back(forCycles); // setting the index of the alarms related to this collector
			if ((int)alarm->getAlarmLevel() > (int)highestLevel) { // finding the highest alarm level for this collector
				highestLevel = alarm->getAlarmLevel(); // updating highest level
			}
		}
		forCycles++; // incrementing for cycles
	}
}

void MyGraphicDataCollector::clearAlarmsDataPointers() {
	indexOfAlarms->clear();
	nrOfAttachedAlarms = 0;
	highestLevel = mUtils::almLvl::NONE;
}

mUtils::almLvl MyGraphicDataCollector::getCurrentAlarmLevel() {
	return currentAlarmLevel;
}

int MyGraphicDataCollector::getAlarmsFired() {
	return alarmsFired;
}

std::vector<std::string>* MyGraphicDataCollector::getAlarmsInformation() {
	return alarmsInformation;
}

mUtils::almLvl MyGraphicDataCollector::calculateAlarmStatus() {
	mUtils::almLvl toReturnLevel = mUtils::almLvl::NONE; 
	std::string graphName = mName.ToStdString();
	if (nrOfAttachedAlarms == 0) {
		return toReturnLevel; // No alarms attached to this collector
	}
	for (auto& alarm : *mUtils::alarms) {
		if (alarm->getAlarmGraphName().find(graphName) != std::string::npos) {
			if (Values.size() >= 2) {
				double lastValuesYDifference = (Values.at(Values.size() - 1).m_y - Values.at(Values.size() - 2).m_y);
				double lastValuesXDifference = (Values.at(Values.size() - 1).m_x - Values.at(Values.size() - 2).m_x);
				if (alarm->getType() == 1 || alarm->getType() == 0) { // UP or DOWN
					int thisMax = alarm->getMaxVal();
					int thisMin = alarm->getMinVal();
					if (((thisMax != 0 && abs(lastValuesYDifference) > thisMax) || (thisMin != 0 && abs(lastValuesYDifference) < thisMin))
						&& lastValuesXDifference > alarm->getDuration())
					{
						toReturnLevel = alarm->getAlarmLevel();
						bool changedAlarmLevel = false;
						if ((int)toReturnLevel > (int)currentAlarmLevel) {
							changedAlarmLevel = true;
						}
						currentAlarmLevel = toReturnLevel;
						std::string informationStr = "Alarm: " + alarm->getNameID() + " fired at: " +
							mUtils::timeString() + " y-change: " +
							std::to_string(lastValuesYDifference) +
							" x-change: " + std::to_string(lastValuesXDifference);

						alarmsInformation->push_back(informationStr);
						mUtils::alarmsFiredInfo->push_back(informationStr);
						mUtils::alarmsFiredInfo_printed->push_back(false); // not printed yet
						mUtils::alarmsFired++;
						alarmsFired++;
						alarm->setCounts(alarmsFired);

						if(!isOnAlarm || changedAlarmLevel){
							isOnAlarm = true;
							wxCommandEvent* evt = new wxCommandEvent(mEvt::myEVT_THR_ALARM_TRIGGERED);
							evt->SetString(alarm->getNameID());
							evt->SetInt((int)alarm->getAlarmLevel());
							evt->SetId(alarm->getGraphIndex());
							mUtils::printRelease("Alarm " + alarm->getNameID() + " EVT.");
							wxQueueEvent(wxTheApp->GetTopWindow()->GetEventHandler(), evt);
						}
					}
					/*else {
						isOnAlarm = false;
						toReturnLevel = mUtils::almLvl::NONE;
						currentAlarmLevel = toReturnLevel;
					}*/
				}
				else {
					mUtils::printRelease("Alarm " + alarm->getNameID() + " is not of Temp type.");
				}
			}
		}
	}
	return toReturnLevel;
}

void MyGraphicDataCollector::silenceAlarm() {
	isOnAlarm = false;
}

bool MyGraphicDataCollector::activateAlarm(std::string alarmNameID) {
	std::lock_guard<std::mutex> lock(*mMutex);
	for (auto& alarm : *mUtils::alarms) {
		if (alarm->getNameID().find(mName.ToStdString()) != std::string::npos) {
			if (alarm->getNameID().find(alarmNameID) != std::string::npos) {
				if (!alarm->getStatus()) {
					alarm->setStatus(true);
					return true;
				}
				else {
					mUtils::printRelease("Alarm " + alarmNameID + " is already active.");
					return true;
				}
			}
			else {
				mUtils::printRelease("Alarm " + alarmNameID + " not found.");
				return false; // Alarm not found
			}
		}
		mUtils::printRelease("Alarm " + alarmNameID + " not found.");
	}
	return false; // Alarm not found
}

bool MyGraphicDataCollector::deActivateAlarm(std::string alarmNameID) {
	std::lock_guard<std::mutex> lock(*mMutex);
	for (auto& alarm : *mUtils::alarms) {
		if (alarm->getNameID().find(mName.ToStdString()) != std::string::npos) {
			if (alarm->getNameID().find(alarmNameID) != std::string::npos) {
				if (alarm->getStatus()) {
					alarm->setStatus(false);
					return true;
				}
				else {
					mUtils::printRelease("Alarm " + alarmNameID + " is already inactive.");
					return true;
				}
			}
			else {
				mUtils::printRelease("Alarm " + alarmNameID + " not found.");
				return false; // Alarm not found
			}
		}
		mUtils::printRelease("Alarm " + alarmNameID + " not found.");
	}
	return false; // Alarm not found
}

void MyGraphicDataCollector::clearAllData() {
	std::lock_guard<std::mutex> lock(*mMutex);
	Values.clear();
	pointsTime.clear();
	newDataAvailable = true;
}

void MyGraphicDataCollector::orderDataByX(bool mutexALreadyLocked) {
	if (!mutexALreadyLocked){
		std::lock_guard<std::mutex> lock(*mMutex);
	}

	// Combine Values and pointsTime into a single vector of pairs
	std::vector<std::pair<wxPoint2DDouble, std::chrono::time_point<std::chrono::system_clock>>> combined;
	combined.reserve(Values.size());

	for (size_t i = 0; i < Values.size(); ++i) {
		combined.emplace_back(Values[i], pointsTime[i]);
	}

	// Sort by m_x only
	std::sort(combined.begin(), combined.end(),
		[](const auto& a, const auto& b) {
			return a.first.m_x < b.first.m_x;
		});

	// Unpack sorted data back into Values and pointsTime
	for (size_t i = 0; i < combined.size(); ++i) {
		Values[i] = combined[i].first;
		pointsTime[i] = combined[i].second;
	}

	newDataAvailable = true;
}

void MyGraphicDataCollector::replaceValue(int indexToReplace, double newX, double newY) {
	std::lock_guard<std::mutex> lock(*mMutex);
	if (indexToReplace >= 0 && static_cast<size_t>(indexToReplace) < Values.size()) {
		Values[static_cast<size_t>(indexToReplace)] = wxPoint2DDouble(newX, newY);
		newDataAvailable = true;
	}
}

void MyGraphicDataCollector::removeValue(int indexToRemove) {
	std::lock_guard<std::mutex> lock(*mMutex);
	if (indexToRemove >= 0 && static_cast<size_t>(indexToRemove) < Values.size()) {
		Values.erase(Values.begin() + indexToRemove);
		newDataAvailable = true;
	}
}

void MyGraphicDataCollector::exportCSV(const wxString& filename) {

	std::lock_guard<std::mutex> lock(*mMutex);
	bool directoryCreated =false;
	if(!std::filesystem::exists("exports")){
		directoryCreated = mUtils::createDir("exports");
	}
	else {
		directoryCreated = true;
	}
	if (directoryCreated == true) {
		std::ofstream file(filename.ToStdString());
		if (file.is_open()) {
			file << "X,Y,time\n"; // Header
			for (size_t i = 0; i < Values.size(); ++i) {
				auto tp = pointsTime.at(i);

				// Break down time_point
				auto duration = tp.time_since_epoch();
				auto micros = std::chrono::duration_cast<std::chrono::microseconds>(duration).count();

				// Convert to system time for calendar fields
				auto secs = std::chrono::time_point_cast<std::chrono::seconds>(tp);
				std::time_t t = std::chrono::system_clock::to_time_t(secs);
				std::tm tm = *std::localtime(&t);

				long long millis = (micros / 1000) % 1000;
				long long microsOnly = micros % 1000;

				char buffer[64];
				std::snprintf(
					buffer, sizeof(buffer),
					"%04d:%02d:%02d_%02d:%02d:%02d:%03lld:%03lld",
					tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
					tm.tm_hour, tm.tm_min, tm.tm_sec,
					millis, microsOnly
				);

				file << Values[i].m_x << ";\t\t\t" << Values[i].m_y << ";\t\t\t" << buffer << "\n";
			}
			file.close();
		}
	}
}

void MyGraphicDataCollector::importCSV(const wxString& filename) {
	std::lock_guard<std::mutex> lock(*mMutex);
    std::ifstream file(filename.ToStdString());
    if (file.is_open()) {
        std::string line;
        std::getline(file, line); // Skip header
        while (std::getline(file, line)) {
            std::istringstream ss(line);
            std::string xStr, yStr, timeStr;

            if (std::getline(ss, xStr, ';') &&
                std::getline(ss, yStr, ';') &&
                std::getline(ss, timeStr)) {
                
                double x = std::stod(xStr);
                double y = std::stod(yStr);

                // Parse timestamp yyyy:mm:dd_hh:MM:ss:mmm:uuu
                int year, month, day, hour, minute, sec;
                long long millis, micros;
                if (std::sscanf(
                        timeStr.c_str(),
                        "%d:%d:%d_%d:%d:%d:%lld:%lld",
                        &year, &month, &day,
                        &hour, &minute, &sec,
                        &millis, &micros) == 8) {

                    std::tm tm{};
                    tm.tm_year = year - 1900;
                    tm.tm_mon = month - 1;
                    tm.tm_mday = day;
                    tm.tm_hour = hour;
                    tm.tm_min = minute;
                    tm.tm_sec = sec;

                    std::time_t t = std::mktime(&tm);

                    auto base = std::chrono::system_clock::from_time_t(t);
                    base += std::chrono::milliseconds(millis);
                    base += std::chrono::microseconds(micros);

                    Values.push_back(wxPoint2DDouble(x, y));
                    pointsTime.push_back(base);
                }
            }
        }
        file.close();
        orderDataByX(true);
        newDataAvailable = true;
    }
}

void MyGraphicDataCollector::setNewDataAvailable(bool newData) {
	std::lock_guard<std::mutex> lock(*mMutex);
	newDataAvailable = newData;
}

void MyGraphicDataCollector::setColor(wxColour color) {
	std::lock_guard<std::mutex> lock(*mMutex);
	mColor = color;
}

void MyGraphicDataCollector::setName(wxString name) {
	std::lock_guard<std::mutex> lock(*mMutex);
	mName = name;
	legendDescription = mName + " (" + mUnits + ")";
	mUtils::printDebug(wxString::Format("DataCollector name set to: %s ", name).ToStdString());
}

bool MyGraphicDataCollector::hasNewDataAvailable() {
	std::lock_guard<std::mutex> lock(*mMutex);
	return newDataAvailable;
}

void MyGraphicDataCollector::setUnits(wxString units) {
	std::lock_guard<std::mutex> lock(*mMutex);
	mUnits = units;
	legendDescription = mName + " (" + mUnits + ")";
}

void MyGraphicDataCollector::setPrintable(bool toPrintOrNot) {
	std::lock_guard<std::mutex> lock(*mMutex);
	toPrint = toPrintOrNot;
}

bool MyGraphicDataCollector::isPrintable() {
	std::lock_guard<std::mutex> lock(*mMutex);
	return toPrint;
}

wxColour MyGraphicDataCollector::getColor() {
	std::lock_guard<std::mutex> lock(*mMutex);
	return mColor;
}

wxString MyGraphicDataCollector::getName() {
	std::lock_guard<std::mutex> lock(*mMutex);
	return mName;
}

wxString MyGraphicDataCollector::getUnits() {
	std::lock_guard<std::mutex> lock(*mMutex);
	return mUnits;
}

wxString MyGraphicDataCollector::getLegendDescription() {
	std::lock_guard<std::mutex> lock(*mMutex);
	return legendDescription;
}

wxString MyGraphicDataCollector::getStartTimeStr() {
	std::lock_guard<std::mutex> lock(*mMutex);
	std::time_t start_time_t = std::chrono::system_clock::to_time_t(_startTime);
	return wxString(std::ctime(&start_time_t));
}

wxString MyGraphicDataCollector::getPointTimeByIndex(int index) {
	std::lock_guard<std::mutex> lock(*mMutex);
	if (index >= 0 && static_cast<size_t>(index) < pointsTime.size()) {
		auto tp = pointsTime.at(static_cast<size_t>(index));
		std::time_t t = std::chrono::system_clock::to_time_t(tp);
		return wxString(std::ctime(&t));
	}
	return "Index out of range";
}

wxString MyGraphicDataCollector::getPointTimeByXValue(double x) {
	std::lock_guard<std::mutex> lock(*mMutex);
	for (size_t i = 0; i < Values.size(); ++i) {
		if (Values[i].m_x == x) {
			auto tp = pointsTime.at(i);
			std::time_t t = std::chrono::system_clock::to_time_t(tp);
			return wxString(std::ctime(&t));
		}
	}
	return "X value not found";
}

