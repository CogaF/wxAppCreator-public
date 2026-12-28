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
if not "!TC_NAME!"=="msvc" goto :TcBuild
set "CMAKE_GENERATOR="

set "C_SRC=!PREBUILDS_ROOT!\paho_mqtt_c"
set "CPP_SRC=!PREBUILDS_ROOT!\paho_mqtt"
set "OUT_DIR=!DEPS_ROOT!\paho_mqtt"
set "ROBO_COMMON=/FFT /R:1 /W:1 /NFL /NDL /NJH /NJS /NP"
call :FindCMake
if not defined CMAKE_EXE ( echo [ERROR] cmake.exe not found. & exit /b 1 )
for %%A in (x64) do (
    for %%K in (lib dll) do (
        if /i "%%K"=="lib" ( set "SH=OFF" & set "ST=ON" ) else ( set "SH=ON" & set "ST=OFF" )
        for %%C in (Release Debug) do (
            set "STG=!CPP_SRC!\_stage_%%A_%%C_%%K"
            "!CMAKE_EXE!" -S "!C_SRC!" -B "!C_SRC!\_b_%%A_%%K" -A x64 -DPAHO_WITH_SSL=OFF -DPAHO_ENABLE_TESTING=OFF -DPAHO_BUILD_SHARED=!SH! -DPAHO_BUILD_STATIC=!ST! -DCMAKE_POLICY_VERSION_MINIMUM=3.5
            if errorlevel 1 exit /b 1
            "!CMAKE_EXE!" --build "!C_SRC!\_b_%%A_%%K" --config %%C !WXAC_CMAKE_PAR!
            if errorlevel 1 exit /b 1
            "!CMAKE_EXE!" --install "!C_SRC!\_b_%%A_%%K" --config %%C --prefix "!STG!" >nul
            "!CMAKE_EXE!" -S "!CPP_SRC!" -B "!CPP_SRC!\_b_%%A_%%K" -A x64 -DPAHO_WITH_SSL=OFF -DPAHO_BUILD_SHARED=!SH! -DPAHO_BUILD_STATIC=!ST! "-DCMAKE_PREFIX_PATH=!STG!" -DCMAKE_POLICY_VERSION_MINIMUM=3.5
            if errorlevel 1 exit /b 1
            "!CMAKE_EXE!" --build "!CPP_SRC!\_b_%%A_%%K" --config %%C !WXAC_CMAKE_PAR!
            if errorlevel 1 exit /b 1
            "!CMAKE_EXE!" --install "!CPP_SRC!\_b_%%A_%%K" --config %%C --prefix "!STG!" >nul
            set "DST=!OUT_DIR!\%%A\%%C\%%K"
            if not exist "!DST!\" mkdir "!DST!"
            robocopy "!STG!\lib" "!DST!" *.lib /S %ROBO_COMMON% >nul
            if /i "%%K"=="dll" robocopy "!STG!\bin" "!DST!" *.dll /S %ROBO_COMMON% >nul
            if not exist "!OUT_DIR!\include\" robocopy "!STG!\include" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
        )
    )
)
echo [paho_mqtt] Build completed into "!OUT_DIR!".
exit /b 0

:FindCMake
set "CMAKE_EXE="
if exist "%ProgramFiles%\CMake\bin\cmake.exe" (
    set "CMAKE_EXE=%ProgramFiles%\CMake\bin\cmake.exe"
    exit /b 0
)
if exist "%ProgramFiles(x86)%\CMake\bin\cmake.exe" (
    set "CMAKE_EXE=%ProgramFiles(x86)%\CMake\bin\cmake.exe"
    exit /b 0
)
set "_VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "!_VSWHERE!" (
    for /f "usebackq delims=" %%V in (`"!_VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.CMake.Project -property installationPath 2^>nul`) do (
        if exist "%%V\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" (
            set "CMAKE_EXE=%%V\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
            exit /b 0
        )
    )
)
for /f "delims=" %%P in ('where cmake 2^>nul') do (
    echo "%%~fP" | findstr /i /c:"\Strawberry\" >nul 2>&1
    if errorlevel 1 (
        set "CMAKE_EXE=%%~fP"
        exit /b 0
    )
)
exit /b 0
:TcBuild
rem ============================================================================
rem MinGW / Clang toolchains (--toolchain ucrt64|mingw32|clang64|clangarm64|
rem llvm-mingw): see tools\toolchain.bat and docs\COMPILERS.md
rem ============================================================================
echo [INFO] paho_mqtt is not available for !TC_NAME! ^(the two-stage C + C++ build is scripted for MSVC only so far^).
exit /b 0
