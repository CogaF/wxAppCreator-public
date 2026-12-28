@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem ============================================================================
rem build_eigen.bat
rem Stages Eigen (header-only C++ linear algebra library) from
rem <lib_dependencies>\preBuilds\eigen into <lib_dependencies>\eigen\include\.
rem
rem Usage:
rem   build_eigen.bat [dest_lib_dependencies_dir] [-y]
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

set "SRC_DIR=!PREBUILDS_ROOT!\eigen"
set "OUT_DIR=!DEPS_ROOT!\eigen"
set "ROBO_COMMON=/FFT /R:1 /W:1 /NFL /NDL /NJH /NJS /NP"

echo ============================================================================
echo  Stage Eigen (header-only C++ template library)
echo  Source:      !SRC_DIR!
echo  Output:      !OUT_DIR!
echo ============================================================================

if not exist "!SRC_DIR!\Eigen\Dense" (
    echo [ERROR] Eigen headers not found at "!SRC_DIR!\Eigen\Dense".
    echo         Run download_eigen.bat first.
    exit /b 1
)

if exist "!OUT_DIR!\" (
    set "DO_OVERWRITE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_OVERWRITE=1"
    ) else (
        set /p "_ANS=[eigen] '!OUT_DIR!' already exists. Refresh headers? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_OVERWRITE=1"
        if /i "!_ANS!"=="yes" set "DO_OVERWRITE=1"
    )
    if "!DO_OVERWRITE!"=="0" (
        echo [eigen] Cancelled; existing output preserved.
        exit /b 0
    )
)

if not exist "!OUT_DIR!\include\Eigen\" mkdir "!OUT_DIR!\include\Eigen"
robocopy "!SRC_DIR!\Eigen" "!OUT_DIR!\include\Eigen" /S %ROBO_COMMON% /XF CMakeLists.txt >nul
if exist "!SRC_DIR!\unsupported\Eigen\" (
    if not exist "!OUT_DIR!\include\unsupported\Eigen\" mkdir "!OUT_DIR!\include\unsupported\Eigen"
    robocopy "!SRC_DIR!\unsupported\Eigen" "!OUT_DIR!\include\unsupported\Eigen" /S %ROBO_COMMON% /XF CMakeLists.txt >nul
)

echo.
echo ============================================================================
echo [eigen] Staged clean headers into:
echo   !OUT_DIR!\include\Eigen
echo ============================================================================
exit /b 0
