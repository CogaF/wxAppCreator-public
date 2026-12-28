/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of SerialPortManager - see LICENSE.md.
 */

#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

/*!
 * \file RotatingLog.h
 * \brief The long-run log of a port tab: its traffic written continuously into files in a folder -
 * a new file when the current one reaches a size or (optionally) at midnight, the oldest deleted
 * beyond a number of files - so a port can be recorded for weeks without filling the disk.
 * Files: <name>_YYYYMMDD_HHMMSS.log (text, one line per message) or .csv. No GUI:
 * PortSlot writes it, tests/FileTransferSelfTest.cpp checks it.
 */
namespace SerialData {

	struct RotatingLogOptions {
		std::string folder;            /*!< UTF-8 path */
		std::string name = "port";     /*!< the start of the file names */
		uint64_t maxBytes = 10u << 20; /*!< a new file beyond this (0 = no size limit) */
		bool daily = true;             /*!< a new file every day */
		int keepFiles = 30;            /*!< files kept (0 = all) */
		bool csv = false;              /*!< CSV instead of text */
	};
	/*! \brief "folder=...;name=...;mb=10;daily=1;keep=30;csv=0" and back (nullopt if damaged). */
	std::string toString(const RotatingLogOptions& options);
	std::optional<RotatingLogOptions> rotatingLogFromString(const std::string& text);

	/*! \brief One message of the log. */
	struct LogRecord {
		uint64_t epochMs = 0;
		std::string direction;         /*!< "RX", "TX", "TX auto", ... */
		std::vector<uint8_t> bytes;
		std::string note;              /*!< checksum result, error ... */
	};

	/*! \brief Writes records into rotating files (see the file comment). */
	class RotatingLog {
	public:
		/*! \brief Starts (creates the folder if needed); false and error if it cannot. */
		bool open(const RotatingLogOptions& options, uint64_t nowEpochMs, std::string& error);
		void close();
		bool isOpen() const { return file_.is_open(); }
		/*! \brief Writes a record (a new file first when one is due); false if the disk refused. */
		bool write(const LogRecord& record);
		/*! \brief The file written now. */
		const std::filesystem::path& currentPath() const { return path_; }
		/*! \brief Bytes in the current file. */
		uint64_t currentBytes() const { return bytes_; }
		/*! \brief Files started since open(). */
		int filesStarted() const { return started_; }
		/*! \brief The line written for a record (text or CSV). */
		static std::string format(const LogRecord& record, bool csv);

	private:
		bool startFile(uint64_t epochMs);
		void prune();

		RotatingLogOptions options_;
		std::filesystem::path folder_, path_;
		std::ofstream file_;
		uint64_t bytes_ = 0;
		std::string day_;             // YYYYMMDD of the current file
		int started_ = 0;
	};
}
