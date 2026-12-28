@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem ============================================================================
rem build_zlib.bat
rem Builds madler/zlib from <lib_dependencies>\preBuilds\zlib across:
rem   x64 / x86  x  Release / Debug  x  lib (static) / dll (dynamic)
rem Final clean outputs placed in <lib_dependencies>\zlib\:
rem   include\
rem   x64\{Release,Debug}\{lib,dll}\
rem   x86\{Release,Debug}\{lib,dll}\
rem
rem Usage:
rem   build_zlib.bat [dest_lib_dependencies_dir] [-y]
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

set "SRC_DIR=!PREBUILDS_ROOT!\zlib"
set "BUILD_ROOT=!SRC_DIR!\_build"
set "STAGE_ROOT=!SRC_DIR!\_stage"
set "OUT_DIR=!DEPS_ROOT!\zlib"
set "ROBO_COMMON=/FFT /R:1 /W:1 /NFL /NDL /NJH /NJS /NP"

echo ============================================================================
echo  Build zlib
echo  Source:      !SRC_DIR!
echo  Output:      !OUT_DIR!
echo ============================================================================

if not exist "!SRC_DIR!\CMakeLists.txt" (
    echo [ERROR] Source repository not found at "!SRC_DIR!".
    echo         Run download_zlib.bat first.
    exit /b 1
)

call :FindCMake
if not defined CMAKE_EXE (
    echo [ERROR] cmake.exe not found on PATH or inside Visual Studio / Program Files.
    exit /b 1
)
echo [zlib] Using CMake: "!CMAKE_EXE!"

if exist "!OUT_DIR!\" (
    set "DO_OVERWRITE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_OVERWRITE=1"
    ) else (
        set /p "_ANS=[zlib] '!OUT_DIR!' already exists. Rebuild and overwrite? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_OVERWRITE=1"
        if /i "!_ANS!"=="yes" set "DO_OVERWRITE=1"
    )
    if "!DO_OVERWRITE!"=="0" (
        echo [zlib] Build cancelled; existing output preserved.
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
    set "BDIR=!BUILD_ROOT!\%%A"
    echo.
    echo [zlib] Configuring %%A ...
    if exist "!BDIR!\CMakeCache.txt" (
        findstr /b /c:"CMAKE_GENERATOR:INTERNAL=Visual Studio" "!BDIR!\CMakeCache.txt" >nul 2>&1
        if errorlevel 1 (
            echo [INFO] Removing incompatible CMake cache in "!BDIR!"...
            rmdir /s /q "!BDIR!"
        )
    )
    "!CMAKE_EXE!" -S "!SRC_DIR!" -B "!BDIR!" -A !CMAKE_ARCH! ^
        -DZLIB_BUILD_EXAMPLES=OFF ^
        -DCMAKE_POLICY_VERSION_MINIMUM=3.5
    if errorlevel 1 (
        echo [ERROR] CMake configure failed for %%A.
        exit /b 1
    )

    for %%C in (Release Debug) do (
        echo [zlib] Building %%A / %%C ^(static + shared^)...
        "!CMAKE_EXE!" --build "!BDIR!" --config %%C !WXAC_CMAKE_PAR!
        if errorlevel 1 (
            echo [ERROR] CMake build failed for %%A / %%C.
            exit /b 1
        )

        set "SDIR=!STAGE_ROOT!\%%A_%%C"
        if exist "!SDIR!\" rmdir /s /q "!SDIR!"
        "!CMAKE_EXE!" --install "!BDIR!" --config %%C --prefix "!SDIR!" >nul
        if errorlevel 1 (
            echo [ERROR] CMake install failed for %%A / %%C.
            exit /b 1
        )

        set "DEST_LIB=!OUT_DIR!\%%A\%%C\lib"
        set "DEST_DLL=!OUT_DIR!\%%A\%%C\dll"
        if not exist "!DEST_LIB!\" mkdir "!DEST_LIB!"
        if not exist "!DEST_DLL!\" mkdir "!DEST_DLL!"

        rem Pick the true static library (libzs*.lib / zlibstatic*.lib) and normalize to zlib.lib
        set "STATIC_LIB="
        if /i "%%C"=="Debug" (
            for %%F in ("!SDIR!\lib\libzsd.lib" "!SDIR!\lib\zlibstaticd.lib" "!SDIR!\lib\zsd.lib" "!BDIR!\%%C\libzsd.lib" "!BDIR!\%%C\zlibstaticd.lib" "!BDIR!\%%C\zsd.lib") do (
                if not defined STATIC_LIB if exist "%%~F" set "STATIC_LIB=%%~F"
            )
        )
        for %%F in ("!SDIR!\lib\libzs.lib" "!SDIR!\lib\zlibstatic.lib" "!SDIR!\lib\zs.lib" "!BDIR!\%%C\libzs.lib" "!BDIR!\%%C\zlibstatic.lib" "!BDIR!\%%C\zs.lib") do (
            if not defined STATIC_LIB if exist "%%~F" set "STATIC_LIB=%%~F"
        )
        if not defined STATIC_LIB (
            for %%F in ("!SDIR!\lib\*zs*.lib" "!SDIR!\lib\*static*.lib" "!BDIR!\%%C\*zs*.lib" "!BDIR!\%%C\*static*.lib") do (
                if not defined STATIC_LIB if exist "%%~F" set "STATIC_LIB=%%~F"
            )
        )
        if not defined STATIC_LIB (
            echo [ERROR] Static zlib library ^(libzs*.lib / zlibstatic*.lib^) not found for %%A / %%C.
            exit /b 1
        )
        copy /y "!STATIC_LIB!" "!DEST_LIB!\zlib.lib" >nul

        rem Pick DLLs and shared import library (non-static *.lib)
        if exist "!SDIR!\bin\" robocopy "!SDIR!\bin" "!DEST_DLL!" *.dll /S %ROBO_COMMON% >nul
        if exist "!BDIR!\%%C\" robocopy "!BDIR!\%%C" "!DEST_DLL!" *.dll %ROBO_COMMON% >nul

        set "IMPORT_LIB="
        if /i "%%C"=="Debug" (
            for %%F in ("!SDIR!\lib\libzd.lib" "!SDIR!\lib\zlibd.lib" "!SDIR!\lib\zd.lib" "!BDIR!\%%C\libzd.lib" "!BDIR!\%%C\zlibd.lib" "!BDIR!\%%C\zd.lib") do (
                if not defined IMPORT_LIB if exist "%%~F" set "IMPORT_LIB=%%~F"
            )
        )
        for %%F in ("!SDIR!\lib\libz.lib" "!SDIR!\lib\zlib.lib" "!SDIR!\lib\z.lib" "!BDIR!\%%C\libz.lib" "!BDIR!\%%C\zlib.lib" "!BDIR!\%%C\z.lib") do (
            if not defined IMPORT_LIB if exist "%%~F" set "IMPORT_LIB=%%~F"
        )
        if not defined IMPORT_LIB (
            for %%F in ("!SDIR!\lib\*.lib" "!BDIR!\%%C\*.lib") do (
                echo "%%~nxF" | findstr /i "static zs" >nul
                if errorlevel 1 (
                    if not defined IMPORT_LIB set "IMPORT_LIB=%%~F"
                )
            )
        )
        if not defined IMPORT_LIB (
            echo [ERROR] Shared import library for zlib not found for %%A / %%C.
            exit /b 1
        )
        copy /y "!IMPORT_LIB!" "!DEST_DLL!\zlib.lib" >nul

        if "!HEADERS_DONE!"=="0" if exist "!SDIR!\include\" (
            if not exist "!OUT_DIR!\include\" mkdir "!OUT_DIR!\include"
            robocopy "!SDIR!\include" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
            set "HEADERS_DONE=1"
        )

        if exist "!SDIR!\" rmdir /s /q "!SDIR!"
    )
)

if exist "!STAGE_ROOT!\" rmdir /s /q "!STAGE_ROOT!"

echo.
echo ============================================================================
echo [zlib] All 8 configurations built successfully into:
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
set "TC_LIB=zlib"
set "TC_SRC=!SRC_DIR!"
set "TC_OUT=!OUT_DIR!"
set "TC_ARGS=-DZLIB_BUILD_EXAMPLES=OFF"
set "TC_ARGS_LIB="
set "TC_ARGS_DLL="
call "%~dp0toolchain.bat" :cmake_build
if errorlevel 1 exit /b 1
rem Normalize names like the MSVC build (zlib.lib): libz.a / libz.dll.a
for %%A in (!TC_ARCH_LIST!) do for %%C in (Release Debug) do (
    set "_ZL=!OUT_DIR!\%%A\%%C\lib"
    set "_ZF="
    if exist "!_ZL!\" for %%F in ("!_ZL!\*.a") do if /i not "%%~nxF"=="libz.a" if not defined _ZF set "_ZF=%%~fF"
    if defined _ZF move /y "!_ZF!" "!_ZL!\libz.a" >nul
    set "_ZD=!OUT_DIR!\%%A\%%C\dll"
    set "_ZF="
    if exist "!_ZD!\" for %%F in ("!_ZD!\*.dll.a") do if /i not "%%~nxF"=="libz.dll.a" if not defined _ZF set "_ZF=%%~fF"
    if defined _ZF copy /y "!_ZF!" "!_ZD!\libz.dll.a" >nul
)
exit /b 0
