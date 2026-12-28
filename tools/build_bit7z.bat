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
call "%~dp0toolchain.bat" :init %*
if errorlevel 1 exit /b 1

set "SRC_BIT7Z=!PREBUILDS_ROOT!\bit7z"
set "SRC_7ZIP=!PREBUILDS_ROOT!\7zip"
set "BUILD_ROOT=!SRC_BIT7Z!\_build"
set "STAGE_ROOT=!SRC_BIT7Z!\_stage"
set "OUT_DIR=!DEPS_ROOT!\bit7z"
set "ROBO_COMMON=/FFT /R:1 /W:1 /NFL /NDL /NJH /NJS /NP"

echo ============================================================================
echo  Build bit7z (static C++ wrapper) + 7za.dll (7-Zip Format7z codec)
echo  bit7z src:   !SRC_BIT7Z!
echo  7-Zip src:   !SRC_7ZIP!
echo  Output:      !OUT_DIR!
echo ============================================================================

if not exist "!SRC_BIT7Z!\CMakeLists.txt" (
    echo [ERROR] bit7z repository not found at "!SRC_BIT7Z!".
    echo         Run download_bit7z.bat first.
    exit /b 1
)
if not exist "!SRC_7ZIP!\CPP\7zip\Bundles\Format7z\makefile" (
    echo [ERROR] 7-Zip Format7z makefile not found at "!SRC_7ZIP!\CPP\7zip\Bundles\Format7z\makefile".
    echo         Run download_bit7z.bat first.
    exit /b 1
)

call :FindCMake
if not defined CMAKE_EXE (
    echo [ERROR] cmake.exe not found on PATH or inside Visual Studio / Program Files.
    exit /b 1
)
echo [bit7z] Using CMake: "!CMAKE_EXE!"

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

call :FindVCVars
if not defined VCVARS_BAT (
    echo [ERROR] vcvarsall.bat not found ^(required to compile 7za.dll with nmake^).
    exit /b 1
)
echo [bit7z] Using vcvarsall: "!VCVARS_BAT!"

if exist "!OUT_DIR!\" (
    set "DO_OVERWRITE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_OVERWRITE=1"
    ) else (
        set /p "_ANS=[bit7z] '!OUT_DIR!' already exists. Rebuild and overwrite? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_OVERWRITE=1"
        if /i "!_ANS!"=="yes" set "DO_OVERWRITE=1"
    )
    if "!DO_OVERWRITE!"=="0" (
        echo [bit7z] Build cancelled; existing output preserved.
        exit /b 0
    )
)

set "HEADERS_DONE=0"

for %%A in (x64 x86) do (
    if /i "%%A"=="x64" (
        set "CMAKE_ARCH=x64"
        set "VC_ARCH=amd64"
        set "NMAKE_OPTS=NEW_COMPILER=1 MY_STATIC_LINK=1 PLATFORM=x64"
    ) else (
        set "CMAKE_ARCH=Win32"
        set "VC_ARCH=x86"
        set "NMAKE_OPTS=NEW_COMPILER=1 MY_STATIC_LINK=1 PLATFORM=x86"
    )

    echo.
    echo [7-Zip] Building 7za.dll for %%A via nmake...
    set "FMT7Z_DIR=!SRC_7ZIP!\CPP\7zip\Bundles\Format7z"
    if exist "!FMT7Z_DIR!\x64\" rmdir /s /q "!FMT7Z_DIR!\x64"
    if exist "!FMT7Z_DIR!\x86\" rmdir /s /q "!FMT7Z_DIR!\x86"
    if exist "!FMT7Z_DIR!\O\"   rmdir /s /q "!FMT7Z_DIR!\O"
    if exist "!FMT7Z_DIR!\%%A\" rmdir /s /q "!FMT7Z_DIR!\%%A"

    call :Build7zaDll "!FMT7Z_DIR!" "!VC_ARCH!" "!NMAKE_OPTS!"
    if errorlevel 1 (
        echo [ERROR] nmake failed for 7za.dll ^(%%A^).
        exit /b 1
    )

    set "BUILT_7ZA="
    for /f "delims=" %%F in ('dir /s /b "!FMT7Z_DIR!\7za.dll" 2^>nul') do (
        if not defined BUILT_7ZA set "BUILT_7ZA=%%~fF"
    )
    if not defined BUILT_7ZA (
        echo [ERROR] 7za.dll was not produced in "!FMT7Z_DIR!" for %%A.
        exit /b 1
    )
    echo [7-Zip] Built %%A DLL: "!BUILT_7ZA!"

    set "BDIR=!BUILD_ROOT!\%%A"
    echo.
    echo [bit7z] Configuring CMake for %%A...
    if exist "!BDIR!\CMakeCache.txt" (
        findstr /b /c:"CMAKE_GENERATOR:INTERNAL=Visual Studio" "!BDIR!\CMakeCache.txt" >nul 2>&1
        if errorlevel 1 (
            echo [INFO] Removing incompatible CMake cache in "!BDIR!"...
            rmdir /s /q "!BDIR!"
        )
    )
    "!CMAKE_EXE!" -S "!SRC_BIT7Z!" -B "!BDIR!" -A !CMAKE_ARCH! ^
        -DBIT7Z_CUSTOM_7ZIP_PATH="!SRC_7ZIP!" ^
        -DBIT7Z_BUILD_TESTS=OFF ^
        -DBIT7Z_BUILD_DOCS=OFF ^
        -DBIT7Z_AUTO_FORMAT=OFF ^
        -DBIT7Z_USE_NATIVE_STRING=OFF ^
        -Wno-dev
    if errorlevel 1 (
        echo [ERROR] CMake configure failed for bit7z ^(%%A^).
        exit /b 1
    )

    for %%C in (Release Debug) do (
        echo [bit7z] Building %%A / %%C ...
        "!CMAKE_EXE!" --build "!BDIR!" --config %%C !WXAC_CMAKE_PAR!
        if errorlevel 1 (
            echo [ERROR] CMake build failed for bit7z ^(%%A / %%C^).
            exit /b 1
        )

        set "SDIR=!STAGE_ROOT!\%%A_%%C"
        if exist "!SDIR!\" rmdir /s /q "!SDIR!"
        "!CMAKE_EXE!" --install "!BDIR!" --config %%C --prefix "!SDIR!" >nul
        if errorlevel 1 (
            echo [ERROR] CMake install failed for bit7z ^(%%A / %%C^).
            exit /b 1
        )

        set "PICKED_LIB="
        for /f "delims=" %%F in ('dir /s /b "!SDIR!\*.lib" 2^>nul') do (
            if not defined PICKED_LIB set "PICKED_LIB=%%~fF"
        )
        if not defined PICKED_LIB (
            for /f "delims=" %%F in ('dir /b /s "!SRC_BIT7Z!\lib\%%A\%%C\*.lib" 2^>nul') do (
                if not defined PICKED_LIB set "PICKED_LIB=%%~fF"
            )
        )
        if not defined PICKED_LIB (
            for /f "delims=" %%F in ('dir /b /s "!SRC_BIT7Z!\lib\Win32\%%C\*.lib" 2^>nul') do (
                if not defined PICKED_LIB set "PICKED_LIB=%%~fF"
            )
        )
        if not defined PICKED_LIB (
            for /f "delims=" %%F in ('dir /s /b "!BDIR!\*.lib" 2^>nul') do (
                echo "%%~fF" | findstr /i "\\%%C\\" >nul && if not defined PICKED_LIB set "PICKED_LIB=%%~fF"
            )
        )
        if not defined PICKED_LIB (
            echo [ERROR] Expected bit7z.lib was not produced in %%A / %%C.
            exit /b 1
        )

        for %%K in (lib dll) do (
            set "DEST_K=!OUT_DIR!\%%A\%%C\%%K"
            if not exist "!DEST_K!\" mkdir "!DEST_K!"
            copy /y "!PICKED_LIB!" "!DEST_K!\bit7z.lib" >nul
        )

        set "DEST_BIN=!OUT_DIR!\%%A\%%C\bin"
        if not exist "!DEST_BIN!\" mkdir "!DEST_BIN!"
        copy /y "!BUILT_7ZA!" "!DEST_BIN!\7za.dll" >nul
        copy /y "!BUILT_7ZA!" "!OUT_DIR!\%%A\%%C\dll\7za.dll" >nul

        if "!HEADERS_DONE!"=="0" (
            if exist "!SDIR!\include\bit7z\" (
                if not exist "!OUT_DIR!\include\" mkdir "!OUT_DIR!\include"
                robocopy "!SDIR!\include" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
                set "HEADERS_DONE=1"
            ) else if exist "!SRC_BIT7Z!\include\bit7z\" (
                if not exist "!OUT_DIR!\include\" mkdir "!OUT_DIR!\include"
                robocopy "!SRC_BIT7Z!\include" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
                set "HEADERS_DONE=1"
            )
        )

        if exist "!SDIR!\" rmdir /s /q "!SDIR!"
    )
)

if exist "!STAGE_ROOT!\" rmdir /s /q "!STAGE_ROOT!"

echo.
echo ============================================================================
echo [bit7z] bit7z.lib + 7za.dll built successfully into:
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
:FindVCVars
set "VCVARS_BAT="
if defined VSINSTALLDIR if exist "!VSINSTALLDIR!\VC\Auxiliary\Build\vcvarsall.bat" (
    set "VCVARS_BAT=!VSINSTALLDIR!\VC\Auxiliary\Build\vcvarsall.bat"
    exit /b 0
)
set "_VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "!_VSWHERE!" (
    for /f "usebackq delims=" %%V in (`"!_VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2^>nul`) do (
        if exist "%%V\VC\Auxiliary\Build\vcvarsall.bat" (
            set "VCVARS_BAT=%%V\VC\Auxiliary\Build\vcvarsall.bat"
            exit /b 0
        )
    )
)
for %%D in (
    "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat"
    "%ProgramFiles%\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvarsall.bat"
    "%ProgramFiles%\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvarsall.bat"
    "%ProgramFiles%\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvarsall.bat"
    "%ProgramFiles(x86)%\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvarsall.bat"
) do (
    if not defined VCVARS_BAT if exist "%%~D" set "VCVARS_BAT=%%~D"
)
exit /b 0

:Build7zaDll
setlocal
set "FMT_DIR=%~1"
set "ARCH_VC=%~2"
set "NM_OPTS=%~3"
set "Platform="
set "CPU="
set "O="
call "!VCVARS_BAT!" !ARCH_VC! >nul
if errorlevel 1 (
    endlocal
    exit /b 1
)
pushd "!FMT_DIR!" || (
    endlocal
    exit /b 1
)
nmake /S !NM_OPTS!
set "NM_RC=!errorlevel!"
popd
endlocal & exit /b %NM_RC%


:TcBuild
rem ============================================================================
rem MinGW / Clang toolchains (--toolchain ucrt64|mingw32|clang64|clangarm64|
rem llvm-mingw): see tools\toolchain.bat and docs\COMPILERS.md
rem ============================================================================
set "TC_LIB=bit7z"
set "TC_SRC=!SRC_BIT7Z!"
set "TC_OUT=!OUT_DIR!"
set "TC_ARGS=-DBIT7Z_CUSTOM_7ZIP_PATH="!SRC_7ZIP!" -DBIT7Z_BUILD_TESTS=OFF -DBIT7Z_BUILD_DOCS=OFF -DBIT7Z_AUTO_FORMAT=OFF -DBIT7Z_USE_NATIVE_STRING=OFF"
set "TC_ARGS_LIB="
set "TC_ARGS_DLL="
set "TC_KINDS=lib"
set "TC_WORK=!SRC_BIT7Z!"
call "%~dp0toolchain.bat" :cmake_build
if errorlevel 1 exit /b 1
rem bit7z is a static library (like the MSVC build, the same .a also goes to dll\).
rem 7za.dll is a plain C/COM DLL, independent of the C++ toolchain: reuse the
rem MSVC-built one when it exists (build_bit7z.bat without --toolchain), or take
rem 7za.dll from the official 7-Zip "Extra" package (https://www.7-zip.org/).
for %%A in (!TC_ARCH_LIST!) do for %%C in (Release Debug) do (
    if exist "!OUT_DIR!\%%A\%%C\lib\" (
        if not exist "!OUT_DIR!\%%A\%%C\dll\" mkdir "!OUT_DIR!\%%A\%%C\dll"
        copy /y "!OUT_DIR!\%%A\%%C\lib\*.a" "!OUT_DIR!\%%A\%%C\dll\" >nul
        if exist "!TC_DEPS_BASE!\bit7z\%%A\%%C\bin\7za.dll" (
            if not exist "!OUT_DIR!\%%A\%%C\bin\" mkdir "!OUT_DIR!\%%A\%%C\bin"
            copy /y "!TC_DEPS_BASE!\bit7z\%%A\%%C\bin\7za.dll" "!OUT_DIR!\%%A\%%C\bin\7za.dll" >nul
            copy /y "!TC_DEPS_BASE!\bit7z\%%A\%%C\bin\7za.dll" "!OUT_DIR!\%%A\%%C\dll\7za.dll" >nul
        ) else (
            echo [WARN] bit7z: no 7za.dll for %%A / %%C - run build_bit7z.bat ^(MSVC^) or copy 7za.dll from the 7-Zip Extra package into "!OUT_DIR!\%%A\%%C\bin".
        )
    )
)
exit /b 0
