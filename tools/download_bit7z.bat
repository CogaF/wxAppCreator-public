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
set "BIT7Z_DIR=!PREBUILDS_DIR!\bit7z"
set "BIT7Z_URL=https://github.com/rikyoz/bit7z.git"
set "SEVENZIP_DIR=!PREBUILDS_DIR!\7zip"
set "SEVENZIP_URL=https://github.com/ip7z/7zip.git"

echo ============================================================================
echo  Download bit7z + 7-Zip sources
echo  bit7z dest: !BIT7Z_DIR!
echo  7-Zip dest: !SEVENZIP_DIR!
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

call :CloneOrUpdate "bit7z" "!BIT7Z_URL!" "!BIT7Z_DIR!"
if errorlevel 1 exit /b 1

call :CloneOrUpdate "7-Zip" "!SEVENZIP_URL!" "!SEVENZIP_DIR!"
if errorlevel 1 exit /b 1

echo.
echo [bit7z] Sources ready in "!PREBUILDS_DIR!".
exit /b 0

:CloneOrUpdate
set "_NAME=%~1"
set "_URL=%~2"
set "_DIR=%~3"

if exist "!_DIR!\.git\" (
    set "DO_UPDATE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_UPDATE=1"
    ) else (
        set /p "_ANS=[!_NAME!] '!_DIR!' already exists. Update via git pull? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_UPDATE=1"
        if /i "!_ANS!"=="yes" set "DO_UPDATE=1"
    )
    if "!DO_UPDATE!"=="0" (
        echo [!_NAME!] Keeping existing clone at "!_DIR!".
        exit /b 0
    )
    echo [!_NAME!] Updating repository...
    git -C "!_DIR!" pull --ff-only
    if errorlevel 1 (
        echo [ERROR] git pull failed in "!_DIR!".
        exit /b 1
    )
    echo [!_NAME!] Update complete.
    exit /b 0
)

if exist "!_DIR!\" (
    set "DO_RECLONE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_RECLONE=1"
    ) else (
        set /p "_ANS=[!_NAME!] '!_DIR!' exists without .git. Replace it? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_RECLONE=1"
        if /i "!_ANS!"=="yes" set "DO_RECLONE=1"
    )
    if "!DO_RECLONE!"=="0" (
        echo [!_NAME!] Aborted without modifying "!_DIR!".
        exit /b 0
    )
    rmdir /s /q "!_DIR!"
    if exist "!_DIR!\" (
        echo [ERROR] Could not remove existing directory "!_DIR!".
        exit /b 1
    )
)

echo [!_NAME!] Cloning !_URL! ...
git clone --depth 1 "!_URL!" "!_DIR!"
if errorlevel 1 (
    echo [ERROR] git clone failed for !_NAME!.
    exit /b 1
)
echo [!_NAME!] Cloned successfully to "!_DIR!".
exit /b 0
