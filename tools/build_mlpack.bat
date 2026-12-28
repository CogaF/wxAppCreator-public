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

rem --toolchain / WXAC_TOOLCHAIN (default msvc = unchanged); see toolchain.bat
set "TC_NO_COMPILER=1"
call "%~dp0toolchain.bat" :init %*
if errorlevel 1 exit /b 1

set "SRC_DIR=!PREBUILDS_ROOT!\mlpack"
set "ENS_DIR=!PREBUILDS_ROOT!\mlpack_ensmallen"
set "ARMA_DIR=!PREBUILDS_ROOT!\mlpack_armadillo"
set "OUT_DIR=!DEPS_ROOT!\mlpack"
set "ROBO_COMMON=/FFT /R:1 /W:1 /NFL /NDL /NJH /NJS /NP"

echo ============================================================================
echo  Install mlpack ^(Header-Only + Ensmallen + Armadillo headers^)
echo  Source: !SRC_DIR!
echo  Output: !OUT_DIR!
echo ============================================================================

if not exist "!SRC_DIR!\" (
    echo [ERROR] Source repository not found at "!SRC_DIR!". Run download_mlpack.bat first.
    exit /b 1
)

if exist "!OUT_DIR!\" (
    set "DO_OVERWRITE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_OVERWRITE=1"
    ) else (
        set /p "_ANS=[mlpack] '!OUT_DIR!' already exists. Rebuild and overwrite? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_OVERWRITE=1"
        if /i "!_ANS!"=="yes" set "DO_OVERWRITE=1"
    )
    if "!DO_OVERWRITE!"=="0" (
        echo [mlpack] Install cancelled; existing output preserved.
        exit /b 0
    )
)

rem Ensure helper repos exist even if preBuilds\mlpack was cloned prior to helper setup
if not exist "!ENS_DIR!\include\ensmallen.hpp" (
    echo [mlpack] Fetching missing helper ensmallen...
    if exist "!ENS_DIR!\" rmdir /s /q "!ENS_DIR!"
    git clone --depth 1 "https://github.com/mlpack/ensmallen.git" "!ENS_DIR!"
    if errorlevel 1 ( echo [ERROR] Failed to clone ensmallen. & exit /b 1 )
)
if not exist "!ARMA_DIR!\include\armadillo" (
    echo [mlpack] Fetching missing helper armadillo-code...
    if exist "!ARMA_DIR!\" rmdir /s /q "!ARMA_DIR!"
    git clone --depth 1 "https://gitlab.com/conradsnicta/armadillo-code.git" "!ARMA_DIR!"
    if errorlevel 1 ( echo [ERROR] Failed to clone armadillo-code. & exit /b 1 )
)

if not exist "!OUT_DIR!\include\" mkdir "!OUT_DIR!\include"
if exist "!SRC_DIR!\src\mlpack.hpp" copy /y "!SRC_DIR!\src\mlpack.hpp" "!OUT_DIR!\include\mlpack.hpp" >nul
if exist "!SRC_DIR!\src\mlpack\" robocopy "!SRC_DIR!\src\mlpack" "!OUT_DIR!\include\mlpack" /S %ROBO_COMMON% >nul
if exist "!ENS_DIR!\include\" robocopy "!ENS_DIR!\include" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
if exist "!ARMA_DIR!\include\" robocopy "!ARMA_DIR!\include" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul

rem Ensure Armadillo config.hpp is generated from config.hpp.cmake when installing raw headers
if not exist "!OUT_DIR!\include\armadillo_bits\config.hpp" (
    if exist "!ARMA_DIR!\include\armadillo_bits\config.hpp.cmake" (
        powershell -NoProfile -Command ^
          "$txt = Get-Content -Raw -LiteralPath '!ARMA_DIR!\include\armadillo_bits\config.hpp.cmake'; " ^
          "$txt = $txt -replace '#cmakedefine ARMA_USE_LAPACK','// #undef ARMA_USE_LAPACK' " ^
          "            -replace '#cmakedefine ARMA_USE_BLAS','// #undef ARMA_USE_BLAS' " ^
          "            -replace '#cmakedefine ARMA_USE_HDF5','// #undef ARMA_USE_HDF5' " ^
          "            -replace '#cmakedefine ([A-Za-z0-9_]+)','// #undef $1'; " ^
          "Set-Content -LiteralPath '!OUT_DIR!\include\armadillo_bits\config.hpp' -Value $txt -Encoding ASCII"
    )
)

if not exist "!OUT_DIR!\include\mlpack.hpp" ( echo [ERROR] Missing mlpack.hpp in "!OUT_DIR!\include". & exit /b 1 )
if not exist "!OUT_DIR!\include\ensmallen.hpp" ( echo [ERROR] Missing ensmallen.hpp in "!OUT_DIR!\include". & exit /b 1 )
if not exist "!OUT_DIR!\include\armadillo" ( echo [ERROR] Missing armadillo in "!OUT_DIR!\include". & exit /b 1 )

echo [mlpack] Headers ^(mlpack + ensmallen + armadillo^) installed cleanly into "!OUT_DIR!\include".
exit /b 0
