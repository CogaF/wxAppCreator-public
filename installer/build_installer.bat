@echo off
rem Copyright (C) 2026 Fation Coga
rem SPDX-License-Identifier: LicenseRef-Proprietary
rem This file is part of wxAppCreator (private source; see LICENSE.md).
rem
rem Builds the wxAppCreator Windows installer (and optional wxAppCreator-libs.zip archive).
rem
rem Usage:
rem   installer\build_installer.bat                     package existing builds under Builds\
rem   installer\build_installer.bat build               MSBuild x64 Release + Release_DLL first
rem   installer\build_installer.bat --libs <path>       also pack C++ libs from <path> into wxAppCreator-libs.zip
rem   installer\build_installer.bat -y                  non-interactive (no prompt on single variant)

setlocal EnableExtensions EnableDelayedExpansion

cd /d "%~dp0.."
set "REPO=%CD%"
set "APP_NAME=wxAppCreator"
set "APP_EXE=wxappcreator.exe"
set "CLI_EXE=wxappcreator-cli.exe"
set "ISS_FILE=%REPO%\installer\wxAppCreator.iss"
set "BUILDS=%REPO%\Builds"

set "DOBUILD=0"
set "ASSUMEYES=0"
if not defined BUNDLE_LIBS set "BUNDLE_LIBS=0"
if not defined EXCLUDE_INTERMEDIATE set "EXCLUDE_INTERMEDIATE=1"

:parse_args
if "%~1"=="" goto :args_done
if /i "%~1"=="build" (
    set "DOBUILD=1"
    shift
    goto :parse_args
)
if /i "%~1"=="-y" (
    set "ASSUMEYES=1"
    shift
    goto :parse_args
)
if /i "%~1"=="/y" (
    set "ASSUMEYES=1"
    shift
    goto :parse_args
)
if /i "%~1"=="--libs" (
    set "BUNDLE_LIBS=1"
    set "LIBS_ROOT=%~2"
    shift
    shift
    goto :parse_args
)
if exist "%~1" set "BUILDS=%~f1"
shift
goto :parse_args

:args_done

rem --- Locate Inno Setup 6
set "ISCC="
for %%P in ("%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" "%ProgramFiles%\Inno Setup 6\ISCC.exe" "%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe") do (
    if not defined ISCC if exist "%%~P" set "ISCC=%%~P"
)
if not defined ISCC for /f "delims=" %%P in ('where ISCC.exe 2^>nul') do if not defined ISCC set "ISCC=%%P"
if not defined ISCC (
    echo Inno Setup 6 ^(ISCC.exe^) not found. Install from https://jrsoftware.org/isdl.php and try again.
    goto :fail
)

rem --- Locate shared win-installer-kit
set "SHARED_KIT="
if defined COGAF_INSTALLER_KIT if exist "%COGAF_INSTALLER_KIT%\shared_setup.iss" set "SHARED_KIT=%COGAF_INSTALLER_KIT%"
if not defined SHARED_KIT if exist "%REPO%\..\win-installer-kit\shared_setup.iss" (
    for %%K in ("%REPO%\..\win-installer-kit") do set "SHARED_KIT=%%~fK"
)
if not defined SHARED_KIT if exist "%REPO%\installer\deps\win-installer-kit\shared_setup.iss" (
    set "SHARED_KIT=%REPO%\installer\deps\win-installer-kit"
)
if not defined SHARED_KIT (
    echo Could not find win-installer-kit ^(shared_setup.iss^).
    echo Checked %%COGAF_INSTALLER_KIT%%, %REPO%\..\win-installer-kit, and %REPO%\installer\deps\win-installer-kit.
    goto :fail
)
echo Using win-installer-kit: %SHARED_KIT%

rem --- Optional MSBuild
if "%DOBUILD%"=="1" (
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if not exist "!VSWHERE!" ( echo vswhere.exe not found: is Visual Studio installed? & goto :fail )
    set "MSBUILD="
    for /f "usebackq delims=" %%M in (`"!VSWHERE!" -latest -requires Microsoft.Component.MSBuild -find MSBuild\**\Bin\MSBuild.exe`) do if not defined MSBUILD set "MSBUILD=%%M"
    if not defined MSBUILD ( echo MSBuild.exe not found & goto :fail )
    for %%C in (Release Release_DLL) do (
        echo Building %%C ^| x64 ...
        "!MSBUILD!" "%REPO%\wxAppCreator.sln" /m /nologo /v:minimal /p:Configuration=%%C /p:Platform=x64 /t:wxAppCreator;wxAppCreatorCLI
        if errorlevel 1 ( echo Build %%C ^| x64 failed. & goto :fail )
    )
    for %%C in (Release Release_DLL) do (
        "!MSBUILD!" "%REPO%\wxAppCreator.sln" /m /nologo /v:minimal /p:Configuration=%%C /p:Platform=Win32 /t:wxAppCreator;wxAppCreatorCLI >nul 2>&1
    )
)

rem --- Probe built binaries
set "HAVE_X64_STATIC=0"
set "HAVE_X64_DYNAMIC=0"
if exist "%BUILDS%\x64\Release\%APP_EXE%"     set "HAVE_X64_STATIC=1"
if exist "%BUILDS%\x64\Release_DLL\%APP_EXE%" set "HAVE_X64_DYNAMIC=1"
if defined INSTALLER_SKIP_X64_STATIC  set "HAVE_X64_STATIC=0"
if defined INSTALLER_SKIP_X64_DYNAMIC set "HAVE_X64_DYNAMIC=0"

if "%HAVE_X64_STATIC%%HAVE_X64_DYNAMIC%"=="00" (
    echo No x64 Release build found under %BUILDS%\x64\^(Release^|Release_DLL^).
    echo Run Visual Studio or build_installer.bat build first.
    goto :fail
)

if "%HAVE_X64_STATIC%%HAVE_X64_DYNAMIC%" NEQ "11" (
    if "%HAVE_X64_STATIC%"=="1" ( set "ONLYONE=Release (static)" ) else ( set "ONLYONE=Release_DLL (dynamic)" )
    echo.
    echo Only one x64 variant selected/found: !ONLYONE!.
    if "%ASSUMEYES%"=="0" (
        set /p ANS=Continue packaging with only !ONLYONE! ? [y/N]
        if /i not "!ANS!"=="y" if /i not "!ANS!"=="yes" ( echo Aborted. & goto :fail )
    )
)

set "HAVE_X86_STATIC=0"
set "HAVE_X86_DYNAMIC=0"
if exist "%BUILDS%\Win32\Release\%APP_EXE%"     set "HAVE_X86_STATIC=1"
if exist "%BUILDS%\Win32\Release_DLL\%APP_EXE%" set "HAVE_X86_DYNAMIC=1"
if defined INSTALLER_SKIP_X86 set "HAVE_X86_STATIC=0" & set "HAVE_X86_DYNAMIC=0"
set "HAVEX86=0"
if "%HAVE_X86_STATIC%%HAVE_X86_DYNAMIC%"=="11" set "HAVEX86=1"

rem --- Read version from VERSION + git commit count
set "VERSION=0.1.0"
if exist "%REPO%\VERSION" (
    for /f "usebackq tokens=* delims=" %%V in ("%REPO%\VERSION") do if not "%%V"=="" set "VERSION=%%V"
)
set "VERSION_NUM=%VERSION%"
for /f "tokens=1-3 delims=.-+" %%A in ("%VERSION%") do (
    set "VMAJ=%%A" & set "VMIN=%%B" & set "VPAT=%%C"
)
if not defined VMAJ set "VMAJ=0"
if not defined VMIN set "VMIN=1"
if not defined VPAT set "VPAT=0"
set "COMMIT=0"
for /f %%C in ('git -C "%REPO%" rev-list --count HEAD 2^>nul') do set /a COMMIT=%%C-1
if %COMMIT% LSS 0 set "COMMIT=0"
set "VERSION_NUM=%VMAJ%.%VMIN%.%VPAT%.%COMMIT%"
echo %APP_NAME% %VERSION% ^(build %VERSION_NUM%^)

rem --- Stage VC++ redistributable
set "SHARED_REDIST="
if defined COGAF_SHARED_REDIST set "SHARED_REDIST=%COGAF_SHARED_REDIST%"
if not defined SHARED_REDIST (
    pushd "%REPO%\..\.." 2>nul
    if not errorlevel 1 ( set "SHARED_REDIST=!CD!\redist" & popd )
)
set "LOCAL_REDIST=%REPO%\installer\redist"
set "REDIST="
for %%R in ("%SHARED_REDIST%" "%LOCAL_REDIST%") do (
    if not defined REDIST if exist "%%~R\vc_redist.x64.exe" set "REDIST=%%~R"
)
if not defined REDIST (
    set "REDIST=%LOCAL_REDIST%"
    if not exist "!REDIST!" mkdir "!REDIST!"
    echo Downloading vc_redist.x64.exe into !REDIST! ...
    curl -L --fail -o "!REDIST!\vc_redist.x64.exe" "https://aka.ms/vs/17/release/vc_redist.x64.exe"
    if errorlevel 1 ( echo Download failed. Place vc_redist.x64.exe in !REDIST!. & goto :fail )
)
for /f "usebackq delims=" %%F in (`powershell -NoProfile -Command "(Get-Item '%REDIST%\vc_redist.x64.exe').VersionInfo.FileVersion"`) do set "RT_x64=%%F"
set "RT_x86=%RT_x64%"
if "%HAVEX86%"=="1" (
    if not exist "%REDIST%\vc_redist.x86.exe" (
        echo Downloading vc_redist.x86.exe into %REDIST% ...
        curl -L --fail -o "%REDIST%\vc_redist.x86.exe" "https://aka.ms/vs/17/release/vc_redist.x86.exe"
        if errorlevel 1 ( echo Download failed. Place vc_redist.x86.exe in %REDIST%. & goto :fail )
    )
    for /f "usebackq delims=" %%F in (`powershell -NoProfile -Command "(Get-Item '%REDIST%\vc_redist.x86.exe').VersionInfo.FileVersion"`) do set "RT_x86=%%F"
)

rem --- Stage standalone 7zr.exe so setup.exe can extract .7z archives without external installs
if not exist "%REDIST%\7zr.exe" (
    echo Downloading standalone 7zr.exe into %REDIST% ...
    curl -L --fail -o "%REDIST%\7zr.exe" "https://www.7-zip.org/a/7zr.exe"
    if errorlevel 1 (
        echo [WARN] Could not download 7zr.exe; installer will rely on 7-Zip or Windows tar if needed.
        del "%REDIST%\7zr.exe" >nul 2>&1
    )
)

rem --- Optional: bundle C++ libraries archive into installer\Output\wxAppCreator-libs.7z
set "OUTPUT_DIR=%REPO%\installer\Output"
if not exist "%OUTPUT_DIR%" mkdir "%OUTPUT_DIR%"
set "LIBS_ARCH_7Z=%OUTPUT_DIR%\wxAppCreator-libs.7z"
set "LIBS_ARCH_ZIP=%OUTPUT_DIR%\wxAppCreator-libs.zip"

if not "%BUNDLE_LIBS%"=="1" goto :after_libs_pack

if not defined REUSE_LIBS set "REUSE_LIBS="
if "%REUSE_LIBS%"=="1" (
    if exist "%LIBS_ARCH_7Z%" (
        echo Already OK - reusing existing %LIBS_ARCH_7Z% ^(skipping re-pack^).
        goto :after_libs_pack
    )
    if exist "%LIBS_ARCH_ZIP%" (
        echo Already OK - reusing existing %LIBS_ARCH_ZIP% ^(skipping re-pack^).
        goto :after_libs_pack
    )
)

if "%REUSE_LIBS%"=="" if exist "%LIBS_ARCH_7Z%" (
    if "%ASSUMEYES%"=="0" (
        echo.
        set /p "_LIBS_ANS=wxAppCreator-libs.7z already exists in Output\. Already OK - skip re-packing? [Y/n]: "
        if /i "!_LIBS_ANS!"=="" set "REUSE_LIBS=1"
        if /i "!_LIBS_ANS!"=="y" set "REUSE_LIBS=1"
        if /i "!_LIBS_ANS!"=="yes" set "REUSE_LIBS=1"
    ) else (
        set "REUSE_LIBS=1"
    )
    if "!REUSE_LIBS!"=="1" (
        echo Reusing existing %LIBS_ARCH_7Z%.
        goto :after_libs_pack
    )
)

if not defined LIBS_ROOT (
    echo BUNDLE_LIBS=1 but LIBS_ROOT is empty.
    goto :fail
)
set "PS_ARGS=-LibsRoot "!LIBS_ROOT!" -OutArchive "%LIBS_ARCH_7Z%""
if defined LIBS_FOLDERS set "PS_ARGS=!PS_ARGS! -Folders "!LIBS_FOLDERS!""
if "%EXCLUDE_INTERMEDIATE%"=="1" set "PS_ARGS=!PS_ARGS! -ExcludeIntermediate"
powershell -NoProfile -ExecutionPolicy Bypass -File "%REPO%\installer\pack_libs.ps1" !PS_ARGS!
if errorlevel 1 ( echo Failed to archive C++ libraries. & goto :fail )

:after_libs_pack

rem --- Compile setup.exe with Inno Setup 6
"%ISCC%" /Qp ^
    "/DAppVersion=%VERSION%" "/DAppVersionNum=%VERSION_NUM%" ^
    "/DSharedKitDir=%SHARED_KIT%" ^
    "/DRepoDir=%REPO%" "/DBuildsDir=%BUILDS%" "/DRedistDir=%REDIST%" ^
    "/DRuntimeX64=%RT_x64%" "/DRuntimeX86=%RT_x86%" ^
    "/DHaveX64Static=%HAVE_X64_STATIC%" "/DHaveX64Dynamic=%HAVE_X64_DYNAMIC%" ^
    "/DHaveX86=%HAVEX86%" ^
    %INSTALLER_EXTRA_DEFS% ^
    "%ISS_FILE%"
if errorlevel 1 ( echo Inno Setup compilation failed. & goto :fail )

echo.
echo Done: %OUTPUT_DIR%\%APP_NAME% %VERSION% setup.exe
if exist "%LIBS_ARCH_7Z%" (
    echo Libs: %LIBS_ARCH_7Z% ^(keep beside setup.exe when distributing offline^)
) else if exist "%LIBS_ARCH_ZIP%" (
    echo Libs: %LIBS_ARCH_ZIP% ^(keep beside setup.exe when distributing offline^)
)
exit /b 0

:fail
echo.
pause
exit /b 1
