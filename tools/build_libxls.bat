@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem ============================================================================
rem build_libxls.bat
rem Builds libxls/libxls from <lib_dependencies>\preBuilds\libxls across:
rem   x64 / x86  x  Release / Debug  x  lib (static) / dll (dynamic)
rem All build wrapper/intermediate files stay inside <lib_dependencies>\preBuilds\libxls\_cmake
rem and \_build; final clean outputs are placed in <lib_dependencies>\libxls\:
rem   include\
rem   x64\{Release,Debug}\{lib,dll}\
rem   x86\{Release,Debug}\{lib,dll}\
rem
rem Usage:
rem   build_libxls.bat [dest_lib_dependencies_dir] [-y]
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

set "SRC_DIR=!PREBUILDS_ROOT!\libxls"
set "CMAKE_WRAPPER=!SRC_DIR!\_cmake"
set "BUILD_ROOT=!SRC_DIR!\_build"
set "OUT_DIR=!DEPS_ROOT!\libxls"
set "ROBO_COMMON=/FFT /R:1 /W:1 /NFL /NDL /NJH /NJS /NP"

echo ============================================================================
echo  Build libxls
echo  Source:      !SRC_DIR!
echo  Output:      !OUT_DIR!
echo ============================================================================

if not exist "!SRC_DIR!\src\xls.c" (
    echo [ERROR] Source repository not found at "!SRC_DIR!".
    echo         Run download_libxls.bat first.
    exit /b 1
)

call :FindCMake
if not defined CMAKE_EXE (
    echo [ERROR] cmake.exe not found on PATH or inside Visual Studio / Program Files.
    exit /b 1
)
echo [libxls] Using CMake: "!CMAKE_EXE!"

if exist "!OUT_DIR!\" (
    set "DO_OVERWRITE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_OVERWRITE=1"
    ) else (
        set /p "_ANS=[libxls] '!OUT_DIR!' already exists. Rebuild and overwrite? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_OVERWRITE=1"
        if /i "!_ANS!"=="yes" set "DO_OVERWRITE=1"
    )
    if "!DO_OVERWRITE!"=="0" (
        echo [libxls] Build cancelled; existing output preserved.
        exit /b 0
    )
)

rem Detect package version from configure.ac if present, fallback to 1.6.4
set "PKG_VER=1.6.4"
if exist "!SRC_DIR!\configure.ac" (
    for /f "usebackq tokens=2 delims=[]" %%V in (`findstr /r "AC_INIT" "!SRC_DIR!\configure.ac" 2^>nul`) do (
        rem keep fallback unless simple match found
    )
)

if not exist "!CMAKE_WRAPPER!\" mkdir "!CMAKE_WRAPPER!"

> "!CMAKE_WRAPPER!\config.h" (
    echo #ifndef LIBXLS_WIN_CONFIG_H
    echo #define LIBXLS_WIN_CONFIG_H
    echo #define PACKAGE_NAME "libxls"
    echo #define PACKAGE_TARNAME "libxls"
    echo #define PACKAGE_VERSION "%PKG_VER%"
    echo #define PACKAGE_STRING "libxls %PKG_VER%"
    echo #define LIBXLS_MAJOR_VERSION 1
    echo #define LIBXLS_MINOR_VERSION 6
    echo #define LIBXLS_MICRO_VERSION 4
    echo #define STDC_HEADERS 1
    echo #ifndef _CRT_SECURE_NO_WARNINGS
    echo #define _CRT_SECURE_NO_WARNINGS 1
    echo #endif
    echo #endif
)

> "!CMAKE_WRAPPER!\CMakeLists.txt" (
    echo cmake_minimum_required^(VERSION 3.16^)
    echo project^(libxls LANGUAGES C^)
    echo set^(CMAKE_C_STANDARD 11^)
    echo option^(BUILD_SHARED_LIBS "Build shared library" OFF^)
    echo set^(LIBXLS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.."^)
    echo add_library^(xlsreader
    echo     "${LIBXLS_ROOT}/src/xls.c"
    echo     "${LIBXLS_ROOT}/src/xlstool.c"
    echo     "${LIBXLS_ROOT}/src/endian.c"
    echo     "${LIBXLS_ROOT}/src/locale.c"
    echo     "${LIBXLS_ROOT}/src/ole.c"
    echo ^)
    echo set_target_properties^(xlsreader PROPERTIES
    echo     OUTPUT_NAME "xlsreader"
    echo     WINDOWS_EXPORT_ALL_SYMBOLS ON
    echo ^)
    echo target_include_directories^(xlsreader
    echo     PUBLIC "${LIBXLS_ROOT}/include"
    echo     PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
    echo ^)
    echo target_compile_definitions^(xlsreader PRIVATE HAVE_CONFIG_H=1 _CRT_SECURE_NO_WARNINGS=1^)
)

if not exist "!OUT_DIR!\include\" mkdir "!OUT_DIR!\include"
robocopy "!SRC_DIR!\include" "!OUT_DIR!\include" *.h /S %ROBO_COMMON% >nul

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

for %%A in (x64 x86) do (
    if /i "%%A"=="x64" (
        set "CMAKE_ARCH=x64"
    ) else (
        set "CMAKE_ARCH=Win32"
    )
    for %%K in (lib dll) do (
        if /i "%%K"=="lib" (
            set "SHARED_FLAG=OFF"
        ) else (
            set "SHARED_FLAG=ON"
        )
        set "BDIR=!BUILD_ROOT!\%%A_%%K"
        echo.
        echo [libxls] Configuring %%A / %%K ^(BUILD_SHARED_LIBS=!SHARED_FLAG!^)...
        if exist "!BDIR!\CMakeCache.txt" (
            findstr /b /c:"CMAKE_GENERATOR:INTERNAL=Visual Studio" "!BDIR!\CMakeCache.txt" >nul 2>&1
            if errorlevel 1 (
                echo [INFO] Removing incompatible CMake cache in "!BDIR!"...
                rmdir /s /q "!BDIR!"
            )
        )
        "!CMAKE_EXE!" -S "!CMAKE_WRAPPER!" -B "!BDIR!" -A !CMAKE_ARCH! -DBUILD_SHARED_LIBS=!SHARED_FLAG!
        if errorlevel 1 (
            echo [ERROR] CMake configure failed for %%A / %%K.
            exit /b 1
        )

        for %%C in (Release Debug) do (
            echo [libxls] Building %%A / %%C / %%K ...
            "!CMAKE_EXE!" --build "!BDIR!" --config %%C !WXAC_CMAKE_PAR!
            if errorlevel 1 (
                echo [ERROR] CMake build failed for %%A / %%C / %%K.
                exit /b 1
            )

            set "DEST_BIN=!OUT_DIR!\%%A\%%C\%%K"
            if not exist "!DEST_BIN!\" mkdir "!DEST_BIN!"

            if exist "!BDIR!\%%C\xlsreader.lib" copy /y "!BDIR!\%%C\xlsreader.lib" "!DEST_BIN!\xlsreader.lib" >nul
            if /i "%%K"=="dll" (
                if exist "!BDIR!\%%C\xlsreader.dll" copy /y "!BDIR!\%%C\xlsreader.dll" "!DEST_BIN!\xlsreader.dll" >nul
            )
            if not exist "!DEST_BIN!\xlsreader.lib" (
                echo [ERROR] Expected output "!DEST_BIN!\xlsreader.lib" was not produced.
                exit /b 1
            )
        )
    )
)

echo.
echo ============================================================================
echo [libxls] All 8 configurations built successfully into:
echo   !OUT_DIR!
echo ============================================================================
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
set "TC_LIB=libxls"
set "TC_SRC=!CMAKE_WRAPPER!"
set "TC_OUT=!OUT_DIR!"
set "TC_ARGS="
set "TC_ARGS_LIB="
set "TC_ARGS_DLL="
call "%~dp0toolchain.bat" :cmake_build
if errorlevel 1 exit /b 1
exit /b 0
