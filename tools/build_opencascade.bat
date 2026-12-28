@echo off
setlocal EnableExtensions EnableDelayedExpansion

set "AUTO_YES=0"
set "FORCE_REBUILD=0"
set "CUSTOM_DEST="
set "_TC_SKIP=0"
for %%A in (%*) do (
    if "!_TC_SKIP!"=="1" (
        set "_TC_SKIP=0"
    ) else if /i "%%~A"=="--toolchain" (
        set "_TC_SKIP=1"
    ) else if /i "%%~A"=="--force" (
        set "FORCE_REBUILD=1"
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

set "SRC_DIR=!PREBUILDS_ROOT!\opencascade"
set "CMAKE_SRC=!SRC_DIR!"
set "BUILD_ROOT=!SRC_DIR!\_build"
set "STAGE_ROOT=!SRC_DIR!\_stage"
set "OUT_DIR=!DEPS_ROOT!\opencascade"
set "ROBO_COMMON=/FFT /R:1 /W:1 /NFL /NDL /NJH /NJS /NP"

echo ============================================================================
echo  Build OpenCASCADE (OCCT)
echo  Source: !CMAKE_SRC!
echo  Output: !OUT_DIR!
echo ============================================================================

if not exist "!CMAKE_SRC!\CMakeLists.txt" (
    echo [ERROR] CMakeLists.txt not found at "!CMAKE_SRC!". Run download_opencascade.bat first.
    exit /b 1
)

call :FindCMake
if not defined CMAKE_EXE (
    echo [ERROR] cmake.exe not found on PATH or inside Visual Studio / Program Files.
    exit /b 1
)
echo [opencascade] Using CMake: "!CMAKE_EXE!"

if exist "!OUT_DIR!\" (
    set "DO_OVERWRITE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_OVERWRITE=1"
    ) else (
        set /p "_ANS=[opencascade] '!OUT_DIR!' already exists. Rebuild and overwrite? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_OVERWRITE=1"
        if /i "!_ANS!"=="yes" set "DO_OVERWRITE=1"
    )
    if "!DO_OVERWRITE!"=="0" (
        echo [opencascade] Build cancelled; existing output preserved.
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

set "TrackFileAccess=false"
set "HEADERS_DONE=0"
if exist "!OUT_DIR!\include\*.hxx" set "HEADERS_DONE=1"

set "CUR_REV="
for /f "delims=" %%R in ('git -C "!SRC_DIR!" rev-parse HEAD 2^>nul') do set "CUR_REV=%%R"
set "PREV_REV="
if exist "!OUT_DIR!\.wxac_src_rev" (
    set /p PREV_REV=<"!OUT_DIR!\.wxac_src_rev"
)
set "SRC_CHANGED=1"
if defined CUR_REV if "!CUR_REV!"=="!PREV_REV!" set "SRC_CHANGED=0"
if "!FORCE_REBUILD!"=="1" set "SRC_CHANGED=1"

for %%A in (x64) do (
    if /i "%%A"=="x64" ( set "CMAKE_ARCH=x64" ) else ( set "CMAKE_ARCH=Win32" )
    for %%K in (lib dll) do (
        if /i "%%K"=="lib" (
            set "SHARED_FLAG=OFF"
            set "STATIC_FLAG=ON"
            set "LIB_TYPE=Static"
        ) else (
            set "SHARED_FLAG=ON"
            set "STATIC_FLAG=OFF"
            set "LIB_TYPE=Shared"
        )

        set "_NEED_REL=1"
        set "_NEED_DBG=1"
        if "!SRC_CHANGED!"=="0" (
            if /i "%%K"=="lib" (
                if exist "!OUT_DIR!\%%A\Release\lib\*.lib" set "_NEED_REL=0"
                if exist "!OUT_DIR!\%%A\Debug\lib\*.lib" set "_NEED_DBG=0"
            ) else (
                if exist "!OUT_DIR!\%%A\Release\dll\*.dll" if exist "!OUT_DIR!\%%A\Release\dll\*.lib" set "_NEED_REL=0"
                if exist "!OUT_DIR!\%%A\Debug\dll\*.dll" if exist "!OUT_DIR!\%%A\Debug\dll\*.lib" set "_NEED_DBG=0"
            )
        )

        set "_SKIP_KIND=0"
        if "!_NEED_REL!"=="0" if "!_NEED_DBG!"=="0" set "_SKIP_KIND=1"
        if "!_SKIP_KIND!"=="1" (
            echo [opencascade] Skipping %%A / %%K ^(already built, no source changes^).
        ) else (
            set "BDIR=!BUILD_ROOT!\%%A_%%K"
            echo.
            if exist "!BDIR!\CMakeCache.txt" (
                findstr /b /c:"CMAKE_GENERATOR:INTERNAL=Visual Studio" "!BDIR!\CMakeCache.txt" >nul 2>&1
                if errorlevel 1 (
                    echo [INFO] Removing incompatible CMake cache in "!BDIR!"...
                    rmdir /s /q "!BDIR!"
                )
            )
            if exist "!BDIR!\CMakeCache.txt" (
                if /i "%%K"=="lib" ( set "_BAD_TYPE=Shared" ) else ( set "_BAD_TYPE=Static" )
                findstr /i /c:"BUILD_LIBRARY_TYPE:" "!BDIR!\CMakeCache.txt" | findstr /i /c:"=!_BAD_TYPE!" >nul 2>&1
                if not errorlevel 1 (
                    echo [INFO] Removing stale CMake cache ^(BUILD_LIBRARY_TYPE=!_BAD_TYPE!^) in "!BDIR!"...
                    rmdir /s /q "!BDIR!"
                )
            )
            if not exist "!BDIR!\CMakeCache.txt" (
                echo [opencascade] Configuring %%A / %%K ^(BUILD_LIBRARY_TYPE=!LIB_TYPE!^)...
                "!CMAKE_EXE!" -S "!CMAKE_SRC!" -B "!BDIR!" -A !CMAKE_ARCH! ^
                    -DCMAKE_POLICY_VERSION_MINIMUM=3.5 ^
                    -DCMAKE_POLICY_DEFAULT_CMP0091=NEW ^
                    -DCMAKE_MSVC_RUNTIME_LIBRARY="MultiThreaded$<$<CONFIG:Debug>:Debug>DLL" ^
                    -DBUILD_LIBRARY_TYPE=!LIB_TYPE! -DBUILD_MODULE_Draw=OFF -DBUILD_MODULE_Visualization=OFF -DUSE_FREETYPE=OFF -DUSE_TK=OFF -DUSE_TCL=OFF -DBUILD_SHARED_LIBS=!SHARED_FLAG! ^
                    -DCMAKE_SHARED_LINKER_FLAGS="/INCREMENTAL:NO" ^
                    -Wno-dev
                if errorlevel 1 (
                    echo [ERROR] CMake configure failed for opencascade %%A / %%K.
                    exit /b 1
                )
            ) else (
                echo [opencascade] Reusing existing CMake configuration in "!BDIR!"...
            )

            for %%C in (Release Debug) do (
                set "_DO_CFG=1"
                if /i "%%C"=="Release" if "!_NEED_REL!"=="0" set "_DO_CFG=0"
                if /i "%%C"=="Debug" if "!_NEED_DBG!"=="0" set "_DO_CFG=0"

                if "!_DO_CFG!"=="0" (
                    echo [opencascade] Keeping existing %%A / %%C / %%K ^(already built, no source changes^).
                ) else (
                    set "_OLD_CL=!_CL_!"
                    if /i "%%C"=="Debug" set "_CL_=/Z7"

                    echo [opencascade] Building %%A / %%C / %%K ...
                    "!CMAKE_EXE!" --build "!BDIR!" --config %%C !WXAC_CMAKE_PAR! -- /p:TrackFileAccess=false !WXAC_MSBUILD_PAR!
                    if errorlevel 1 (
                        set "_CL_=!_OLD_CL!"
                        echo [ERROR] CMake build failed for opencascade %%A / %%C / %%K.
                        exit /b 1
                    )
                    set "_CL_=!_OLD_CL!"

                    set "SDIR=!STAGE_ROOT!\%%A_%%C_%%K"
                    if exist "!SDIR!\" rmdir /s /q "!SDIR!"
                    "!CMAKE_EXE!" --install "!BDIR!" --config %%C --prefix "!SDIR!" >nul 2>&1

                    set "DEST_BIN=!OUT_DIR!\%%A\%%C\%%K"
                    if not exist "!DEST_BIN!\" mkdir "!DEST_BIN!"

                    if exist "!SDIR!\" (
                        for /f "delims=" %%F in ('dir /s /b "!SDIR!\*.lib" 2^>nul') do copy /y "%%~fF" "!DEST_BIN!\" >nul
                    )
                    if not exist "!DEST_BIN!\*.lib" if exist "!BDIR!\" (
                        for /f "delims=" %%F in ('dir /s /b "!BDIR!\*.lib" 2^>nul') do copy /y "%%~fF" "!DEST_BIN!\" >nul
                    )
                    if not exist "!DEST_BIN!\*.lib" (
                        echo [ERROR] No .lib files found for opencascade %%A / %%C / %%K in "!SDIR!" or "!BDIR!".
                        exit /b 1
                    )

                    if /i "%%K"=="dll" (
                        if exist "!SDIR!\" (
                            for /f "delims=" %%F in ('dir /s /b "!SDIR!\*.dll" 2^>nul') do copy /y "%%~fF" "!DEST_BIN!\" >nul
                        )
                        if not exist "!DEST_BIN!\*.dll" if exist "!BDIR!\" (
                            for /f "delims=" %%F in ('dir /s /b "!BDIR!\*.dll" 2^>nul') do copy /y "%%~fF" "!DEST_BIN!\" >nul
                        )
                    )

                    if "!HEADERS_DONE!"=="0" (
                        if exist "!SDIR!\inc\" (
                            if not exist "!OUT_DIR!\include\" mkdir "!OUT_DIR!\include"
                            robocopy "!SDIR!\inc" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
                            set "HEADERS_DONE=1"
                        ) else if exist "!SDIR!\include\" (
                            if not exist "!OUT_DIR!\include\" mkdir "!OUT_DIR!\include"
                            robocopy "!SDIR!\include" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
                            set "HEADERS_DONE=1"
                        ) else if exist "!SRC_DIR!\inc\" (
                            if not exist "!OUT_DIR!\include\" mkdir "!OUT_DIR!\include"
                            robocopy "!SRC_DIR!\inc" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
                            set "HEADERS_DONE=1"
                        ) else if exist "!SRC_DIR!\include\" (
                            if not exist "!OUT_DIR!\include\" mkdir "!OUT_DIR!\include"
                            robocopy "!SRC_DIR!\include" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
                            set "HEADERS_DONE=1"
                        )
                    )
                    if exist "!SDIR!\" rmdir /s /q "!SDIR!"
                )
            )
        )
    )
)

if defined CUR_REV (
    if not exist "!OUT_DIR!\" mkdir "!OUT_DIR!"
    > "!OUT_DIR!\.wxac_src_rev" echo !CUR_REV!
)


if exist "!STAGE_ROOT!\" rmdir /s /q "!STAGE_ROOT!"
echo.
echo [opencascade] Build completed into "!OUT_DIR!".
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
set "TC_LIB=opencascade"
set "TC_SRC=!CMAKE_SRC!"
set "TC_OUT=!OUT_DIR!"
set "TC_ARGS=-DBUILD_MODULE_Draw=OFF -DBUILD_MODULE_Visualization=OFF -DUSE_FREETYPE=OFF -DUSE_TK=OFF -DUSE_TCL=OFF"
set "TC_ARGS_LIB="
set "TC_ARGS_DLL="
set "TC_ARCH_FILTER=x64 arm64"
call "%~dp0toolchain.bat" :cmake_build
if errorlevel 1 exit /b 1
exit /b 0
