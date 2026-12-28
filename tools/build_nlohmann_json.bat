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

rem --toolchain / WXAC_TOOLCHAIN (default msvc = unchanged); see toolchain.bat
set "TC_NO_COMPILER=1"
call "%~dp0toolchain.bat" :init %*
if errorlevel 1 exit /b 1

set "SRC_DIR=!PREBUILDS_ROOT!\nlohmann_json"
set "OUT_DIR=!DEPS_ROOT!\nlohmann_json"
set "ROBO_COMMON=/FFT /R:1 /W:1 /NFL /NDL /NJH /NJS /NP"

echo ============================================================================
echo  Install nlohmann/json ^(Header-Only^)
echo  Source: !SRC_DIR!
echo  Output: !OUT_DIR!
echo ============================================================================

if not exist "!SRC_DIR!\include\nlohmann\json.hpp" (
    echo [ERROR] Source repository not found at "!SRC_DIR!".
    echo         Run download_nlohmann_json.bat first.
    exit /b 1
)

if exist "!OUT_DIR!\" (
    set "DO_OVERWRITE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_OVERWRITE=1"
    ) else (
        set /p "_ANS=[nlohmann_json] '!OUT_DIR!' already exists. Rebuild and overwrite? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_OVERWRITE=1"
        if /i "!_ANS!"=="yes" set "DO_OVERWRITE=1"
    )
    if "!DO_OVERWRITE!"=="0" (
        echo [nlohmann_json] Build cancelled; existing output preserved.
        exit /b 0
    )
)

if not exist "!OUT_DIR!\include\nlohmann\" mkdir "!OUT_DIR!\include\nlohmann"
if exist "!SRC_DIR!\single_include\nlohmann\json.hpp" (
    copy /y "!SRC_DIR!\single_include\nlohmann\json.hpp" "!OUT_DIR!\include\nlohmann\json.hpp" >nul
) else (
    robocopy "!SRC_DIR!\include\nlohmann" "!OUT_DIR!\include\nlohmann" /S %ROBO_COMMON% >nul
)

echo [nlohmann_json] Headers installed cleanly into "!OUT_DIR!\include".
exit /b 0
