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
) else if defined LIBS_ROOT (
    set "DEPS_ROOT=%LIBS_ROOT%"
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
set "TARGET_DIR=!PREBUILDS_DIR!\mlpack"
set "REPO_URL=https://github.com/mlpack/mlpack.git"

echo ============================================================================
echo  Download mlpack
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
        set /p "_ANS=[mlpack] '!TARGET_DIR!' already exists. Update via git pull? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_UPDATE=1"
        if /i "!_ANS!"=="yes" set "DO_UPDATE=1"
    )
    if "!DO_UPDATE!"=="0" (
        echo [mlpack] Keeping existing clone at "!TARGET_DIR!".
        goto :AfterPrimary
    )
    echo [mlpack] Updating repository...
    git -C "!TARGET_DIR!" pull --ff-only >nul 2>&1
    if errorlevel 1 (
        echo [WARN] git pull skipped or failed ^(tag/shallow clone^) in "!TARGET_DIR!".
    ) else (
        echo [mlpack] Update complete.
    )
    goto :AfterPrimary
)

if exist "!TARGET_DIR!\" (
    set "DO_RECLONE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_RECLONE=1"
    ) else (
        set /p "_ANS=[mlpack] '!TARGET_DIR!' exists without .git. Replace it? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_RECLONE=1"
        if /i "!_ANS!"=="yes" set "DO_RECLONE=1"
    )
    if "!DO_RECLONE!"=="0" (
        echo [mlpack] Aborted without modifying "!TARGET_DIR!".
        exit /b 0
    )
    rmdir /s /q "!TARGET_DIR!"
)

echo [mlpack] Cloning %REPO_URL% ...
git clone --depth 1 "%REPO_URL%" "!TARGET_DIR!"
if errorlevel 1 (
    echo [ERROR] git clone failed for mlpack.
    exit /b 1
)

:AfterPrimary

set "EXTRA_DIR=!PREBUILDS_DIR!\mlpack_ensmallen"
if not exist "!EXTRA_DIR!\.git\" (
    if exist "!EXTRA_DIR!\" rmdir /s /q "!EXTRA_DIR!"
    echo [mlpack] Cloning helper ensmallen ^(https://github.com/mlpack/ensmallen.git^) ...
    git clone --depth 1 "https://github.com/mlpack/ensmallen.git" "!EXTRA_DIR!"
    if errorlevel 1 (
        echo [ERROR] git clone failed for ensmallen.
        exit /b 1
    )
) else (
    git -C "!EXTRA_DIR!" pull --ff-only >nul 2>&1
)

set "EXTRA_DIR=!PREBUILDS_DIR!\mlpack_armadillo"
if not exist "!EXTRA_DIR!\.git\" (
    if exist "!EXTRA_DIR!\" rmdir /s /q "!EXTRA_DIR!"
    echo [mlpack] Cloning helper armadillo-code ^(https://gitlab.com/conradsnicta/armadillo-code.git^) ...
    git clone --depth 1 "https://gitlab.com/conradsnicta/armadillo-code.git" "!EXTRA_DIR!"
    if errorlevel 1 (
        echo [ERROR] git clone failed for armadillo-code.
        exit /b 1
    )
) else (
    git -C "!EXTRA_DIR!" pull --ff-only >nul 2>&1
)

echo [mlpack] Download ready at "!TARGET_DIR!".
exit /b 0
