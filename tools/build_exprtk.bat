@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem ============================================================================
rem build_exprtk.bat
rem Stages ArashPartow/exprtk (header-only) from <lib_dependencies>\preBuilds\exprtk
rem into <lib_dependencies>\exprtk\include\exprtk.hpp.
rem
rem Usage:
rem   build_exprtk.bat [dest_lib_dependencies_dir] [-y]
rem ============================================================================

set "AUTO_YES=0"
set "CUSTOM_DEST="
set "_TC_SKIP=0"
for %%A in (%*) do (
    if "!_TC_SKIP!"=="1" (
        set "_TC_SKIP=0"
    ) else if /i "%%~A"=="--toolchain" (
        set "_TC_SKIP=1"
    ) else if /i "%%~A"=="-y" (
        set "AUTO_YES=1"
    ) else if /i "%%~A"=="/y" (
        set "AUTO_YES=1"
    ) else if not defined CUSTOM_DEST (
        set "CUSTOM_DEST=%%~fA"
    )
)

set "SCRIPT_DIR=%~dp0"
if "%SCRIPT_DIR:~-1%"=="\" set "SCRIPT_DIR=%SCRIPT_DIR:~0,-1%"

if defined CUSTOM_DEST (
    set "DEPS_ROOT=%CUSTOM_DEST%"
) else (
    if exist "%SCRIPT_DIR%\..\skeleton\" if exist "%SCRIPT_DIR%\..\libraries\" (
        for %%I in ("%SCRIPT_DIR%\..") do set "DEPS_ROOT=%%~fI\lib_dependencies"
    ) else (
        for %%I in ("%SCRIPT_DIR%") do set "SCRIPT_LEAF=%%~nxI"
        if /i "!SCRIPT_LEAF!"=="lib_dependencies" (
            set "DEPS_ROOT=%SCRIPT_DIR%"
        ) else (
            set "DEPS_ROOT=%SCRIPT_DIR%\lib_dependencies"
        )
    )
)
if "!DEPS_ROOT:~-1!"=="\" set "DEPS_ROOT=!DEPS_ROOT:~0,-1!"

rem --toolchain / WXAC_TOOLCHAIN (default msvc = unchanged); see toolchain.bat
set "TC_NO_COMPILER=1"
call "%~dp0toolchain.bat" :init %*
if errorlevel 1 exit /b 1

set "SRC_DIR=!PREBUILDS_ROOT!\exprtk"
set "OUT_DIR=!DEPS_ROOT!\exprtk"

echo ============================================================================
echo  Stage ExprTk (header-only C++ library)
echo  Source:      !SRC_DIR!
echo  Output:      !OUT_DIR!
echo ============================================================================

if not exist "!SRC_DIR!\exprtk.hpp" (
    echo [ERROR] exprtk.hpp not found at "!SRC_DIR!".
    echo         Run download_exprtk.bat first.
    exit /b 1
)

if exist "!OUT_DIR!\" (
    set "DO_OVERWRITE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_OVERWRITE=1"
    ) else (
        set /p "_ANS=[exprtk] '!OUT_DIR!' already exists. Refresh headers? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_OVERWRITE=1"
        if /i "!_ANS!"=="yes" set "DO_OVERWRITE=1"
    )
    if "!DO_OVERWRITE!"=="0" (
        echo [exprtk] Cancelled; existing output preserved.
        exit /b 0
    )
)

if not exist "!OUT_DIR!\include\" mkdir "!OUT_DIR!\include"
copy /y "!SRC_DIR!\exprtk.hpp" "!OUT_DIR!\include\exprtk.hpp" >nul
if errorlevel 1 (
    echo [ERROR] Failed to copy exprtk.hpp to "!OUT_DIR!\include\".
    exit /b 1
)

echo.
echo ============================================================================
echo [exprtk] Staged clean header into:
echo   !OUT_DIR!\include\exprtk.hpp
echo ============================================================================
exit /b 0
