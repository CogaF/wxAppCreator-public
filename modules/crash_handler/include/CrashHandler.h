/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#pragma once

#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dbghelp.h>
#endif

/*!
 * \file CrashHandler.h
 * \brief Installs an unhandled-exception minidump handler on Windows (loads DbgHelp dynamically).
 */
namespace CrashHandler {

	inline std::wstring& dumpDirectory() {
		static std::wstring dir = L".";
		return dir;
	}

#ifdef _WIN32
	inline LONG WINAPI onUnhandledException(EXCEPTION_POINTERS* info) {
		HMODULE dbg = ::LoadLibraryW(L"dbghelp.dll");
		if (dbg) {
			using WriteDumpFn = BOOL(WINAPI*)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE,
				PMINIDUMP_EXCEPTION_INFORMATION, PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);
			auto writeDump = reinterpret_cast<WriteDumpFn>(::GetProcAddress(dbg, "MiniDumpWriteDump"));
			if (writeDump) {
				const std::wstring path = dumpDirectory() + L"\\crash.dmp";
				HANDLE file = ::CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
				if (file != INVALID_HANDLE_VALUE) {
					MINIDUMP_EXCEPTION_INFORMATION mei{};
					mei.ThreadId = ::GetCurrentThreadId();
					mei.ExceptionPointers = info;
					mei.ClientPointers = FALSE;
					writeDump(::GetCurrentProcess(), ::GetCurrentProcessId(), file, MiniDumpNormal, &mei, nullptr, nullptr);
					::CloseHandle(file);
				}
			}
			::FreeLibrary(dbg);
		}
		return EXCEPTION_EXECUTE_HANDLER;
	}
#endif

	inline void install(const std::wstring& folder) {
		dumpDirectory() = folder;
#ifdef _WIN32
		::SetUnhandledExceptionFilter(onUnhandledException);
#endif
	}

}
