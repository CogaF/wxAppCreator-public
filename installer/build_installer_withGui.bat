@echo off
rem Copyright (C) 2026 Fation Coga
rem SPDX-License-Identifier: LicenseRef-Proprietary
rem This file is part of wxAppCreator (private source; see LICENSE.md).
rem
rem GUI Installer Builder for wxAppCreator + C++ libraries.
rem Launches installer\build_creator_gui.ps1 to pick build variants, privilege mode,
rem and which C++ library folders to bundle, then runs installer\build_installer.bat.

setlocal EnableExtensions EnableDelayedExpansion

cd /d "%~dp0.."
set "REPO=%CD%"
set "BUILDS=%REPO%\Builds"
set "GUI_SCRIPT=%REPO%\installer\build_creator_gui.ps1"

set "HAS_X64_S=0"
set "HAS_X64_D=0"
set "HAS_X86_S=0"
set "HAS_X86_D=0"
if exist "%BUILDS%\x64\Release\wxappcreator.exe"       set "HAS_X64_S=1"
if exist "%BUILDS%\x64\Release_DLL\wxappcreator.exe"   set "HAS_X64_D=1"
if exist "%BUILDS%\Win32\Release\wxappcreator.exe"     set "HAS_X86_S=1"
if exist "%BUILDS%\Win32\Release_DLL\wxappcreator.exe" set "HAS_X86_D=1"

set "CHOICE_FILE=%TEMP%\wxappcreator_installer_%RANDOM%.txt"
if exist "%CHOICE_FILE%" del "%CHOICE_FILE%" >nul 2>&1

powershell -NoProfile -ExecutionPolicy Bypass -STA -File "%GUI_SCRIPT%" ^
    -AppName "wxAppCreator" ^
    -HasX64Static "%HAS_X64_S%" ^
    -HasX64Dynamic "%HAS_X64_D%" ^
    -HasX86Static "%HAS_X86_S%" ^
    -HasX86Dynamic "%HAS_X86_D%" ^
    -ExistingLibs7z "%REPO%\installer\Output\wxAppCreator-libs.7z" ^
    -ExistingLibsZip "%REPO%\installer\Output\wxAppCreator-libs.zip" ^
    -OutFile "%CHOICE_FILE%"

if errorlevel 1 (
    echo Cancelled by user.
    if exist "%CHOICE_FILE%" del "%CHOICE_FILE%" >nul 2>&1
    exit /b 0
)

for /f "usebackq tokens=1,* delims==" %%K in ("%CHOICE_FILE%") do (
    set "%%K=%%L"
)
del "%CHOICE_FILE%" >nul 2>&1

if "%GUI_X64_STATIC%"=="0"  set "INSTALLER_SKIP_X64_STATIC=1"
if "%GUI_X64_DYNAMIC%"=="0" set "INSTALLER_SKIP_X64_DYNAMIC=1"
if "%GUI_X86_STATIC%"=="0" if "%GUI_X86_DYNAMIC%"=="0" set "INSTALLER_SKIP_X86=1"

set "EXTRA_ARGS=-y"
if "%GUI_RUN_MSBUILD%"=="1" set "EXTRA_ARGS=build -y"

set "INSTALLER_EXTRA_DEFS="
if /i "%GUI_PRIV%"=="admin" set "INSTALLER_EXTRA_DEFS=!INSTALLER_EXTRA_DEFS! /DPrivReqAdmin"
if /i "%GUI_PRIV%"=="user"  set "INSTALLER_EXTRA_DEFS=!INSTALLER_EXTRA_DEFS! /DPrivReqUser"
if "%GUI_NO_PREV%"=="1"     set "INSTALLER_EXTRA_DEFS=!INSTALLER_EXTRA_DEFS! /DNoPrevInstallCheck"

set "BUNDLE_LIBS=%GUI_BUNDLE_LIBS%"
set "REUSE_LIBS=%GUI_REUSE_LIBS%"
set "LIBS_ROOT=%GUI_LIBS_ROOT%"
set "LIBS_FOLDERS=%GUI_LIBS_FOLDERS%"
set "EXCLUDE_INTERMEDIATE=%GUI_EXCLUDE_INTERMEDIATE%"

call "%~dp0build_installer.bat" %EXTRA_ARGS%
exit /b %ERRORLEVEL%
