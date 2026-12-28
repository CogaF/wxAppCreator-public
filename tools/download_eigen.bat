@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem ============================================================================
rem download_eigen.bat
rem Clones or updates libeigen/eigen (shallow) ONLY inside
rem <lib_dependencies>\preBuilds\eigen.
rem
rem Usage:
rem   download_eigen.bat [dest_lib_dependencies_dir] [-y]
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

if defined PREBUILDS_ROOT (
    set "PREBUILDS_DIR=!PREBUILDS_ROOT!"
) else (
    set "PREBUILDS_DIR=!DEPS_ROOT!\preBuilds"
)
set "TARGET_DIR=!PREBUILDS_DIR!\eigen"
set "REPO_URL=https://gitlab.com/libeigen/eigen.git"

echo ============================================================================
echo  Download Eigen (3.4 / stable)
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
        set /p "_ANS=[eigen] '!TARGET_DIR!' already exists. Update via git pull? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_UPDATE=1"
        if /i "!_ANS!"=="yes" set "DO_UPDATE=1"
    )
    if "!DO_UPDATE!"=="0" (
        echo [eigen] Keeping existing clone at "!TARGET_DIR!".
        exit /b 0
    )
    echo [eigen] Updating repository...
    git -C "!TARGET_DIR!" pull --ff-only
    if errorlevel 1 (
        echo [ERROR] git pull failed in "!TARGET_DIR!".
        exit /b 1
    )
    echo [eigen] Update complete.
    exit /b 0
)

if exist "!TARGET_DIR!\" (
    set "DO_RECLONE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_RECLONE=1"
    ) else (
        set /p "_ANS=[eigen] '!TARGET_DIR!' exists without .git. Replace it? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_RECLONE=1"
        if /i "!_ANS!"=="yes" set "DO_RECLONE=1"
    )
    if "!DO_RECLONE!"=="0" (
        echo [eigen] Aborted without modifying "!TARGET_DIR!".
        exit /b 0
    )
    rmdir /s /q "!TARGET_DIR!"
    if exist "!TARGET_DIR!\" (
        echo [ERROR] Could not remove existing directory "!TARGET_DIR!".
        exit /b 1
    )
)

echo [eigen] Cloning %REPO_URL% (--branch 3.4 --depth 1) ...
git clone --depth 1 --branch 3.4 "%REPO_URL%" "!TARGET_DIR!"
if errorlevel 1 (
    echo [eigen] Branch 3.4 clone failed, trying default branch...
    git clone --depth 1 "%REPO_URL%" "!TARGET_DIR!"
    if errorlevel 1 (
        echo [ERROR] git clone failed for Eigen.
        exit /b 1
    )
)

echo [eigen] Cloned successfully to "!TARGET_DIR!".
exit /b 0
