@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem ============================================================================
rem build_openxlsx.bat
rem Builds twn39/OpenXLSX-NX from <lib_dependencies>\preBuilds\OpenXLSX across:
rem   x64 / x86  x  Release / Debug  x  lib (static) / dll (dynamic)
rem All build artifacts stay inside <lib_dependencies>\preBuilds\OpenXLSX\_build
rem and final clean outputs are placed in <lib_dependencies>\OpenXLSX\:
rem   include\
rem   x64\{Release,Debug}\{lib,dll}\
rem   x86\{Release,Debug}\{lib,dll}\
rem
rem Usage:
rem   build_openxlsx.bat [dest_lib_dependencies_dir] [-y]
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
call "%~dp0toolchain.bat" :init %*
if errorlevel 1 exit /b 1

set "SRC_DIR=!PREBUILDS_ROOT!\OpenXLSX"
set "BUILD_ROOT=!SRC_DIR!\_build"
set "STAGE_ROOT=!SRC_DIR!\_stage"
set "OUT_DIR=!DEPS_ROOT!\OpenXLSX"
set "ROBO_COMMON=/FFT /R:1 /W:1 /NFL /NDL /NJH /NJS /NP"

echo ============================================================================
echo  Build OpenXLSX-NX
echo  Source:      !SRC_DIR!
echo  Output:      !OUT_DIR!
echo ============================================================================

if not exist "!SRC_DIR!\CMakeLists.txt" (
    echo [ERROR] Source repository not found at "!SRC_DIR!".
    echo         Run download_openxlsx.bat first.
    exit /b 1
)

call :FindCMake
if not defined CMAKE_EXE (
    echo [ERROR] cmake.exe not found on PATH or inside Visual Studio / Program Files.
    exit /b 1
)
echo [openxlsx] Using CMake: "!CMAKE_EXE!"

if exist "!OUT_DIR!\" (
    set "DO_OVERWRITE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_OVERWRITE=1"
    ) else (
        set /p "_ANS=[openxlsx] '!OUT_DIR!' already exists. Rebuild and overwrite? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_OVERWRITE=1"
        if /i "!_ANS!"=="yes" set "DO_OVERWRITE=1"
    )
    if "!DO_OVERWRITE!"=="0" (
        echo [openxlsx] Build cancelled; existing output preserved.
        exit /b 0
    )
)

if exist "!BUILD_ROOT!\" (
    if not "!AUTO_YES!"=="1" (
        set "_CLEAN_BUILD=0"
        set /p "_CLEAN_ANS=Previous build traces found in '!BUILD_ROOT!'. Clean and rebuild from scratch? [y/N] (N=keep & resume): "
        if /i "!_CLEAN_ANS!"=="y" set "_CLEAN_BUILD=1"
        if /i "!_CLEAN_ANS!"=="yes" set "_CLEAN_BUILD=1"
        if "!_CLEAN_BUILD!"=="1" (
            echo [INFO] Cleaning previous build folder "!BUILD_ROOT!"...
            rmdir /s /q "!BUILD_ROOT!"
            if defined STAGE_ROOT if exist "!STAGE_ROOT!\" rmdir /s /q "!STAGE_ROOT!"
        )
    )
)

if not "!TC_NAME!"=="msvc" goto :TcBuild
set "CMAKE_GENERATOR="

set "HEADERS_DONE=0"

for %%A in (x64 x86) do (
    if /i "%%A"=="x64" (
        set "CMAKE_ARCH=x64"
    ) else (
        set "CMAKE_ARCH=Win32"
    )
    for %%K in (lib dll) do (
        if /i "%%K"=="lib" (
            set "LIB_TYPE=STATIC"
        ) else (
            set "LIB_TYPE=SHARED"
        )
        set "BDIR=!BUILD_ROOT!\%%A_%%K"
        echo.
        echo [openxlsx] Configuring %%A / %%K ^(OPENXLSX_LIBRARY_TYPE=!LIB_TYPE!^)...
        if exist "!BDIR!\CMakeCache.txt" (
            findstr /b /c:"CMAKE_GENERATOR:INTERNAL=Visual Studio" "!BDIR!\CMakeCache.txt" >nul 2>&1
            if errorlevel 1 (
                echo [INFO] Removing incompatible CMake cache in "!BDIR!"...
                rmdir /s /q "!BDIR!"
            )
        )
        "!CMAKE_EXE!" -S "!SRC_DIR!" -B "!BDIR!" -A !CMAKE_ARCH! ^
            -DOPENXLSX_LIBRARY_TYPE=!LIB_TYPE! ^
            -DBUILD_SHARED_LIBS=OFF ^
            -DOPENXLSX_BUILD_TESTS=OFF ^
            -DOPENXLSX_BUILD_BENCHMARKS=OFF ^
            -DOPENXLSX_CREATE_DOCS=OFF ^
            -DCMAKE_POLICY_VERSION_MINIMUM=3.5
        if errorlevel 1 (
            echo [ERROR] CMake configure failed for %%A / %%K.
            exit /b 1
        )

        for %%C in (Release Debug) do (
            echo [openxlsx] Building %%A / %%C / %%K ...
            "!CMAKE_EXE!" --build "!BDIR!" --config %%C !WXAC_CMAKE_PAR!
            if errorlevel 1 (
                echo [ERROR] CMake build failed for %%A / %%C / %%K.
                exit /b 1
            )

            set "SDIR=!STAGE_ROOT!\%%A_%%C_%%K"
            if exist "!SDIR!\" rmdir /s /q "!SDIR!"
            "!CMAKE_EXE!" --install "!BDIR!" --config %%C --prefix "!SDIR!" >nul
            if errorlevel 1 (
                echo [ERROR] CMake install failed for %%A / %%C / %%K.
                exit /b 1
            )

            set "DEST_BIN=!OUT_DIR!\%%A\%%C\%%K"
            if not exist "!DEST_BIN!\" mkdir "!DEST_BIN!"

            if exist "!SDIR!\lib\" robocopy "!SDIR!\lib" "!DEST_BIN!" *.lib /S %ROBO_COMMON% >nul
            if /i "%%K"=="dll" (
                if exist "!SDIR!\bin\" robocopy "!SDIR!\bin" "!DEST_BIN!" *.dll /S %ROBO_COMMON% >nul
            )

            rem Collect dependent static/import libs from build tree matching config (e.g. pugixml, zip, zlib, mbedcrypto)
            call :CollectBuildLibs "!BDIR!" "%%C" "!DEST_BIN!" "%%K"

            if "!HEADERS_DONE!"=="0" if exist "!SDIR!\include\" (
                if not exist "!OUT_DIR!\include\" mkdir "!OUT_DIR!\include"
                robocopy "!SDIR!\include" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
                if exist "!SRC_DIR!\third_party\fast_float\include\fast_float\" (
                    if not exist "!OUT_DIR!\include\fast_float\" mkdir "!OUT_DIR!\include\fast_float"
                    robocopy "!SRC_DIR!\third_party\fast_float\include\fast_float" "!OUT_DIR!\include\fast_float" /S %ROBO_COMMON% >nul
                )
                set "HEADERS_DONE=1"
            )

            if exist "!SDIR!\" rmdir /s /q "!SDIR!"
        )
    )
)

if exist "!STAGE_ROOT!\" rmdir /s /q "!STAGE_ROOT!"

echo.
echo ============================================================================
echo [openxlsx] All 8 configurations built successfully into:
echo   !OUT_DIR!
echo ============================================================================
exit /b 0

:CollectBuildLibs
set "_BDIR=%~1"
set "_CFG=%~2"
set "_DEST=%~3"
set "_KIND=%~4"
for /f "delims=" %%F in ('dir /s /b "!_BDIR!\*.lib" 2^>nul') do (
    echo "%%~F" | findstr /i "\\CMakeFiles\\" >nul
    if errorlevel 1 (
        echo "%%~dpF" | findstr /i "\\!_CFG!\\" >nul
        if not errorlevel 1 (
            copy /y "%%~F" "!_DEST!\%%~nxF" >nul
        )
    )
)
if /i "!_KIND!"=="dll" (
    for /f "delims=" %%F in ('dir /s /b "!_BDIR!\*.dll" 2^>nul') do (
        echo "%%~F" | findstr /i "\\CMakeFiles\\" >nul
        if errorlevel 1 (
            echo "%%~dpF" | findstr /i "\\!_CFG!\\" >nul
            if not errorlevel 1 (
                copy /y "%%~F" "!_DEST!\%%~nxF" >nul
            )
        )
    )
)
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
set "TC_LIB=openxlsx"
set "TC_SRC=!SRC_DIR!"
set "TC_OUT=!OUT_DIR!"
set "TC_ARGS=-DBUILD_SHARED_LIBS=OFF -DOPENXLSX_BUILD_TESTS=OFF -DOPENXLSX_BUILD_BENCHMARKS=OFF -DOPENXLSX_CREATE_DOCS=OFF"
set "TC_ARGS_LIB=-DOPENXLSX_LIBRARY_TYPE=STATIC"
set "TC_ARGS_DLL=-DOPENXLSX_LIBRARY_TYPE=SHARED"
set "TC_COLLECT_BUILD=1"
call "%~dp0toolchain.bat" :cmake_build
if errorlevel 1 exit /b 1
if exist "!SRC_DIR!\third_party\fast_float\include\fast_float\" (
    if not exist "!OUT_DIR!\include\fast_float\" mkdir "!OUT_DIR!\include\fast_float"
    robocopy "!SRC_DIR!\third_party\fast_float\include\fast_float" "!OUT_DIR!\include\fast_float" /S !TC_ROBO! >nul
)
exit /b 0
