@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem ============================================================================
rem download_openxlsx.bat
rem Clones or updates twn39/OpenXLSX-NX (with submodules) ONLY inside
rem <lib_dependencies>\preBuilds\OpenXLSX.
rem
rem Usage:
rem   download_openxlsx.bat [dest_lib_dependencies_dir] [-y]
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
set "TARGET_DIR=!PREBUILDS_DIR!\OpenXLSX"
set "REPO_URL=https://github.com/twn39/OpenXLSX-NX.git"
rem Its bundled fmt (third_party\fmt) is pinned to 12.1.0: fmt 12.2.x does not compile
rem for 32-bit MinGW. Raise only after checking x86.
set "FMT_TAG=12.1.0"

echo ============================================================================
echo  Download OpenXLSX-NX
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
        set /p "_ANS=[openxlsx] '!TARGET_DIR!' already exists. Update via git pull? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_UPDATE=1"
        if /i "!_ANS!"=="yes" set "DO_UPDATE=1"
    )
    if "!DO_UPDATE!"=="0" (
        echo [openxlsx] Keeping existing clone at "!TARGET_DIR!".
        exit /b 0
    )
    echo [openxlsx] Updating repository and submodules...
    git -C "!TARGET_DIR!" pull --ff-only
    if errorlevel 1 (
        echo [ERROR] git pull failed in "!TARGET_DIR!".
        exit /b 1
    )
    git -C "!TARGET_DIR!" submodule update --init --recursive
    if errorlevel 1 (
        echo [ERROR] git submodule update failed in "!TARGET_DIR!".
        exit /b 1
    )
    echo [openxlsx] Update complete.
    exit /b 0
)

if exist "!TARGET_DIR!\" (
    set "DO_RECLONE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_RECLONE=1"
    ) else (
        set /p "_ANS=[openxlsx] '!TARGET_DIR!' exists without .git. Replace it? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_RECLONE=1"
        if /i "!_ANS!"=="yes" set "DO_RECLONE=1"
    )
    if "!DO_RECLONE!"=="0" (
        echo [openxlsx] Aborted without modifying "!TARGET_DIR!".
        exit /b 0
    )
    rmdir /s /q "!TARGET_DIR!"
    if exist "!TARGET_DIR!\" (
        echo [ERROR] Could not remove existing directory "!TARGET_DIR!".
        exit /b 1
    )
)

echo [openxlsx] Cloning %REPO_URL% --recursive ...
git clone --recursive "%REPO_URL%" "!TARGET_DIR!"
if errorlevel 1 (
    echo [ERROR] git clone failed for OpenXLSX-NX.
    exit /b 1
)

if exist "!TARGET_DIR!\third_party\fmt\" (
    echo [openxlsx] Pinning bundled fmt to %FMT_TAG% ...
    git -C "!TARGET_DIR!\third_party\fmt" fetch --quiet --tags
    git -C "!TARGET_DIR!\third_party\fmt" checkout --quiet "%FMT_TAG%"
    if errorlevel 1 (
        echo [ERROR] Could not check out fmt %FMT_TAG% in "!TARGET_DIR!\third_party\fmt".
        exit /b 1
    )
) else (
    echo [WARN] third_party\fmt not found; bundled fmt was not pinned.
)

echo [openxlsx] Cloned successfully to "!TARGET_DIR!".
exit /b 0
