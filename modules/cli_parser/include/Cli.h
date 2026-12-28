/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of SerialPortManager - see LICENSE.md.
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

/*!
 * \file Cli.h
 * \brief Running a test sequence without windows (for scripts and CI):
 *
 *     SerialPM.exe --run test.seq --port COM3 [--baud 115200] [--frame 8N1] [--flow none|rtscts|xonxoff]
 *                  [--junit report.xml] [--csv log.csv] [--max-seconds 600] [--quiet]
 *     SerialPM.exe --lua script.lua --port COM3 [the same options]   (LuaEngine.h: spm.check / pass / fail)
 *     SerialPM.exe --help
 *
 * The port can also be a network port (tcp://host:port, rfc2217://host:port - NetPort.h).
 * Exit code: 0 passed, 1 failed (or stopped at a failure / the time limit), 2 wrong arguments or
 * script, 3 the port cannot be opened, 4 not licensed (sending needs the license's Sending feature).
 * From cmd.exe a windows program is not waited for: use  start /wait "" SerialPM.exe --run ...
 * (then %ERRORLEVEL% is the exit code). No GUI: App.cpp calls HeadlessRun, tests/SerialDataSelfTest.cpp
 * checks the parsing and the reports.
 */
namespace Cli {

	enum ExitCode { Passed = 0, Failed = 1, BadArguments = 2, PortError = 3, NotLicensed = 4 };

	struct Options {
		bool help = false;
		std::string script;        /*!< path (UTF-8) */
		bool lua = false;          /*!< --lua: a Lua script instead of a test sequence */
		std::string port;
		uint32_t baud = 9600;
		int dataBits = 8;
		char parity = 'N';         /*!< N E O M S */
		double stopBits = 1;       /*!< 1, 1.5, 2 */
		std::string flow = "none"; /*!< none, rtscts, xonxoff */
		std::string junit;         /*!< path, "" = none */
		std::string csv;           /*!< path, "" = none */
		int maxSeconds = 0;        /*!< 0 = no limit */
		bool quiet = false;
	};

	/*! \brief Whether the arguments ask for a run without windows (--run or --help). */
	bool wanted(const std::vector<std::string>& args);
	/*! \brief The options (args without the program name); nullopt and error if wrong. */
	std::optional<Options> parse(const std::vector<std::string>& args, std::string& error);
	/*! \brief The --help text. */
	std::string usage();

	/*! \brief One checked expectation, for the reports. */
	struct Result {
		int line = 0;
		std::string name;          /*!< "line 4: expect \"OK\"" */
		bool passed = false;
		std::string message;       /*!< why it failed */
		uint64_t epochMs = 0;
	};
	/*! \brief JUnit XML: one testsuite (the script), a testcase per expectation. */
	std::string junitXml(const std::string& suite, const std::vector<Result>& results, uint64_t totalMs, const std::string& error = {});
	/*! \brief XML text escaping (& < > " ' and control characters). */
	std::string xmlEscape(const std::string& text);

	/*! \brief Runs the script on the port, printing to stdout; returns the exit code (HeadlessRun.cpp). */
	int run(const Options& options);
}
