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
call "%~dp0toolchain.bat" :init %*
if errorlevel 1 exit /b 1
if not "!TC_NAME!"=="msvc" goto :TcBuild

set "SRC_DIR=!PREBUILDS_ROOT!\skia"
set "OUT_DIR=!DEPS_ROOT!\skia"
set "ROBO_COMMON=/FFT /R:1 /W:1 /NFL /NDL /NJH /NJS /NP"

echo ============================================================================
echo  Build Skia (/MD /MDd MSVC static libs)
echo  Source: !SRC_DIR!
echo  Output: !OUT_DIR!
echo ============================================================================

if not exist "!SRC_DIR!\BUILD.gn" (
    echo [ERROR] Skia source ^(BUILD.gn^) not found at "!SRC_DIR!". Run download_skia.bat first.
    exit /b 1
)

set "FORCE_REBUILD=0"
if exist "!OUT_DIR!\" (
    set "DO_OVERWRITE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_OVERWRITE=1"
    ) else (
        set /p "_ANS=[skia] '!OUT_DIR!' already exists. Build missing / update? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_OVERWRITE=1"
        if /i "!_ANS!"=="yes" set "DO_OVERWRITE=1"
    )
    if "!DO_OVERWRITE!"=="0" (
        echo [skia] Build cancelled; existing output preserved.
        exit /b 0
    )
)

if exist "!SRC_DIR!\out\" (
    if not "!AUTO_YES!"=="1" (
        set "_CLEAN_BUILD=0"
        set /p "_CLEAN_ANS=Previous build traces found in '!SRC_DIR!\out'. Clean and rebuild from scratch? [y/N] (N=keep & resume): "
        if /i "!_CLEAN_ANS!"=="y" set "_CLEAN_BUILD=1"
        if /i "!_CLEAN_ANS!"=="yes" set "_CLEAN_BUILD=1"
        if "!_CLEAN_BUILD!"=="1" (
            echo [INFO] Cleaning previous build folder "!SRC_DIR!\out"...
            rmdir /s /q "!SRC_DIR!\out"
            set "FORCE_REBUILD=1"
        )
    )
)

set "GN_EXE="
if exist "!SRC_DIR!\bin\gn.exe" set "GN_EXE=!SRC_DIR!\bin\gn.exe"
if not defined GN_EXE for /f "delims=" %%G in ('where gn.exe 2^>nul') do if not defined GN_EXE set "GN_EXE=%%~fG"
if not defined GN_EXE (
    echo [ERROR] gn.exe not found in "!SRC_DIR!\bin" or on PATH. Run download_skia.bat first.
    exit /b 1
)

set "NINJA_EXE="
if exist "!SRC_DIR!\third_party\ninja\ninja.exe" set "NINJA_EXE=!SRC_DIR!\third_party\ninja\ninja.exe"
if not defined NINJA_EXE for /f "delims=" %%N in ('where ninja.exe 2^>nul') do if not defined NINJA_EXE set "NINJA_EXE=%%~fN"
if not defined NINJA_EXE (
    echo [ERROR] ninja.exe not found in "!SRC_DIR!\third_party\ninja" or on PATH. Run download_skia.bat first.
    exit /b 1
)

set "_VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VS_INST="
if exist "!_VSWHERE!" for /f "usebackq delims=" %%V in (`"!_VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2^>nul`) do if not defined VS_INST set "VS_INST=%%V"
if not defined VS_INST if exist "!_VSWHERE!" for /f "usebackq delims=" %%V in (`"!_VSWHERE!" -latest -products * -property installationPath 2^>nul`) do if not defined VS_INST set "VS_INST=%%V"
if not defined VS_INST (
    echo [ERROR] Visual Studio installation not found via vswhere.
    exit /b 1
)

set "WIN_VC=!VS_INST!\VC"
set "WIN_TC_VER="
for /f "delims=" %%D in ('dir /b /ad /o-n "!WIN_VC!\Tools\MSVC" 2^>nul') do if not defined WIN_TC_VER set "WIN_TC_VER=%%D"
set "WIN_SDK=%ProgramFiles(x86)%\Windows Kits\10"
set "WIN_SDK_VER="
for /f "delims=" %%D in ('dir /b /ad /o-n "!WIN_SDK!\Include" 2^>nul') do if not defined WIN_SDK_VER set "WIN_SDK_VER=%%D"

if not defined WIN_TC_VER (
    echo [ERROR] MSVC toolset version not found under "!WIN_VC!\Tools\MSVC".
    exit /b 1
)
if not defined WIN_SDK_VER (
    echo [ERROR] Windows SDK version not found under "!WIN_SDK!\Include".
    exit /b 1
)

set "WIN_VC_FWD=!WIN_VC:\=/!"
set "WIN_SDK_FWD=!WIN_SDK:\=/!"
echo [skia] VS VC:  !WIN_VC_FWD! ^(toolset !WIN_TC_VER!^)
echo [skia] WinSDK: !WIN_SDK_FWD! ^(version !WIN_SDK_VER!^)

set "NINJA_JOBS="
if defined WXAC_BUILD_JOBS set "NINJA_JOBS=-j !WXAC_BUILD_JOBS!"

set "CUR_REV="
for /f "delims=" %%R in ('git -C "!SRC_DIR!" rev-parse HEAD 2^>nul') do set "CUR_REV=%%R"
set "PREV_REV="
if exist "!OUT_DIR!\.wxac_src_rev" set /p PREV_REV=<"!OUT_DIR!\.wxac_src_rev"
set "SRC_CHANGED=1"
if defined CUR_REV if "!CUR_REV!"=="!PREV_REV!" set "SRC_CHANGED=0"
if "!FORCE_REBUILD!"=="1" set "SRC_CHANGED=1"

set "HEADERS_DONE=0"
pushd "!SRC_DIR!"

for %%A in (x64 x86) do (
    for %%C in (Release Debug) do (
        set "_NEED=1"
        if "!FORCE_REBUILD!"=="0" if "!SRC_CHANGED!"=="0" if exist "!OUT_DIR!\%%A\%%C\lib\skia.lib" set "_NEED=0"

        if "!_NEED!"=="0" (
            echo [skia] Skipping %%A / %%C ^(already built^).
        ) else (
            if /i "%%C"=="Release" (
                set "IS_DEBUG=false"
                set "IS_OFFICIAL=true"
                set "CRT_FLAG=/MD"
            ) else (
                set "IS_DEBUG=true"
                set "IS_OFFICIAL=false"
                set "CRT_FLAG=/MDd"
            )
            set "ODIR=out\%%C-%%A"
            echo.
            echo [skia] Configuring %%A / %%C ^(!CRT_FLAG!^)...
            "!GN_EXE!" gen "!ODIR!" --args="is_debug=!IS_DEBUG! is_official_build=!IS_OFFICIAL! is_trivial_abi=false target_cpu=\"%%A\" win_vc=\"!WIN_VC_FWD!\" win_toolchain_version=\"!WIN_TC_VER!\" win_sdk=\"!WIN_SDK_FWD!\" win_sdk_version=\"!WIN_SDK_VER!\" skia_use_system_expat=false skia_use_system_icu=false skia_use_system_libjpeg_turbo=false skia_use_system_libpng=false skia_use_system_libwebp=false skia_use_system_zlib=false skia_use_freetype=true skia_use_harfbuzz=true skia_pdf_subset_harfbuzz=true skia_use_system_freetype2=false skia_use_system_harfbuzz=false extra_cflags=[\"!CRT_FLAG!\"]"
            if errorlevel 1 (
                popd
                echo [ERROR] gn gen failed for skia %%A / %%C.
                exit /b 1
            )

            echo [skia] Building %%A / %%C ...
            "!NINJA_EXE!" !NINJA_JOBS! -C "!ODIR!" skia
            if errorlevel 1 (
                popd
                echo [ERROR] ninja build failed for skia %%A / %%C.
                exit /b 1
            )

            set "DEST_BIN=!OUT_DIR!\%%A\%%C\lib"
            if not exist "!DEST_BIN!\" mkdir "!DEST_BIN!"
            robocopy "!SRC_DIR!\!ODIR!" "!DEST_BIN!" *.lib %ROBO_COMMON% >nul
            if not exist "!DEST_BIN!\skia.lib" (
                popd
                echo [ERROR] Expected skia.lib not produced in "!SRC_DIR!\!ODIR!".
                exit /b 1
            )
        )
    )
)

popd

if not exist "!OUT_DIR!\include\core\SkCanvas.h" (
    if not exist "!OUT_DIR!\include\" mkdir "!OUT_DIR!\include"
    robocopy "!SRC_DIR!\include" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
)

if defined CUR_REV (
    if not exist "!OUT_DIR!\" mkdir "!OUT_DIR!"
    > "!OUT_DIR!\.wxac_src_rev" echo !CUR_REV!
)

echo [skia] Built into "!OUT_DIR!" ^(/MD Release, /MDd Debug^).
exit /b 0

:TcBuild
rem ============================================================================
rem MinGW / Clang toolchains (--toolchain ucrt64|mingw32|clang64|clangarm64|
rem llvm-mingw): see tools\toolchain.bat and docs\COMPILERS.md
rem ============================================================================
echo [INFO] skia is not available for !TC_NAME! ^(built via gn/ninja MSVC toolchain^).
exit /b 0
