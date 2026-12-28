@echo off
setlocal EnableExtensions EnableDelayedExpansion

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

if defined PREBUILDS_ROOT (
    set "PREBUILDS_DIR=!PREBUILDS_ROOT!"
) else (
    set "PREBUILDS_DIR=!DEPS_ROOT!\preBuilds"
)
set "TARGET_DIR=!PREBUILDS_DIR!\fmt"
set "REPO_URL=https://github.com/fmtlib/fmt.git"
rem Pinned: fmt 12.2.x does not compile for 32-bit MinGW (GCC and Clang, x86 long double).
rem 12.1.0 is the newest release that builds for every toolchain. Raise only after checking x86.
set "REPO_TAG=12.1.0"

echo ============================================================================
echo  Download fmt
echo  Destination: !TARGET_DIR!
echo ============================================================================

where git >nul 2>nul
if errorlevel 1 (
    echo [ERROR] git was not found on PATH. Install Git for Windows and retry.
    exit /b 1
)

if not exist "!PREBUILDS_DIR!\" mkdir "!PREBUILDS_DIR!"
if errorlevel 1 (
    echo [ERROR] Could not create directory "!PREBUILDS_DIR!".
    exit /b 1
)

if exist "!TARGET_DIR!\.git\" (
    set "DO_UPDATE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_UPDATE=1"
    ) else (
        set /p "_ANS=[fmt] '!TARGET_DIR!' already exists. Update via git pull? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_UPDATE=1"
        if /i "!_ANS!"=="yes" set "DO_UPDATE=1"
    )
    if "!DO_UPDATE!"=="0" (
        echo [fmt] Keeping existing clone at "!TARGET_DIR!".
        exit /b 0
    )
    echo [fmt] Updating repository...
    git -C "!TARGET_DIR!" pull --ff-only
    if errorlevel 1 (
        echo [ERROR] git pull failed in "!TARGET_DIR!".
        exit /b 1
    )
    echo [fmt] Update complete.
    exit /b 0
)

if exist "!TARGET_DIR!\" (
    set "DO_RECLONE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_RECLONE=1"
    ) else (
        set /p "_ANS=[fmt] '!TARGET_DIR!' exists without .git. Replace it? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_RECLONE=1"
        if /i "!_ANS!"=="yes" set "DO_RECLONE=1"
    )
    if "!DO_RECLONE!"=="0" (
        echo [fmt] Aborted without modifying "!TARGET_DIR!".
        exit /b 0
    )
    rmdir /s /q "!TARGET_DIR!"
    if exist "!TARGET_DIR!\" (
        echo [ERROR] Could not remove existing directory "!TARGET_DIR!".
        exit /b 1
    )
)

echo [fmt] Cloning %REPO_URL% ^(tag %REPO_TAG%^) ...
git clone --depth 1 --branch "%REPO_TAG%" "%REPO_URL%" "!TARGET_DIR!"
if errorlevel 1 (
    echo [ERROR] git clone failed for fmt.
    exit /b 1
)

echo [fmt] Cloned successfully to "!TARGET_DIR!".
exit /b 0
