/*
 * Copyright (C) 2026 Coga Fation
 * SPDX-License-Identifier: LicenseRef-Proprietary-CogaFation
 * This file is part of wxHexLab - see LICENSE.md.
 */

#pragma once

#include <ctime>
#include <filesystem>
#include <string>

/*!
 * \file Platform.h
 * \brief The small set of operating-system services the rest of the code needs.
 *
 * Everything that has to call the Windows API or a Linux system call lives behind an interface in
 * include/platform/ and is implemented in src/platform/ (Platform_win.cpp under _WIN32,
 * Platform_linux.cpp under __linux__). Both files are always in the source list: each compiles to
 * nothing on the other system, so every IDE builds the same list.
 */
namespace Platform {
	/*! \brief Thread-safe conversion of a time_t to local calendar time. */
	std::tm localTime(std::time_t t);
	/*! \brief Thread-safe conversion of a time_t to UTC calendar time. */
	std::tm utcTime(std::time_t t);
	/*! \brief Sends one line to the debugger output (Windows) or stderr in debug builds (Linux). */
	void debugOutput(const std::string& line);
	/*! \brief Opens a console window for printf debugging (Windows GUI apps); no-op on Linux. */
	void attachDebugConsole();
	/*! \brief Clears that console; no-op on Linux. */
	void clearDebugConsole();
	/*! \brief True if the process runs with administrator (Windows) or root (Linux) rights. */
	bool isElevated();
	/*! \brief Forces the file's data to the disk (fsync / FlushFileBuffers); used by the shredder. */
	bool flushFileToDisk(const std::filesystem::path& path);
	/*! \brief "WIN" or "LIN". */
	const char* tag();
}
