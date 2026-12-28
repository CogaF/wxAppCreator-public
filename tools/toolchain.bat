@echo off
rem ============================================================================
rem toolchain.bat
rem Shared toolchain helper for tools\build_*.bat (see docs\COMPILERS.md).
rem It is CALLED from a build script that already has EnableDelayedExpansion;
rem it has no setlocal on purpose, so the variables it sets stay in the caller.
rem
rem   call "%SCRIPT_DIR%\toolchain.bat" :init %*
rem       Parses --toolchain <msvc|ucrt64|mingw32|clang64|clangarm64|llvm-mingw>
rem       (or --toolchain=<id>) from the build script's arguments, else
rem       %WXAC_TOOLCHAIN%, else msvc. Needs DEPS_ROOT (the normal MSVC
rem       lib_dependencies root) to be set already.
rem       Always sets:  TC_NAME, TC_SUFFIX ("" for msvc), PREBUILDS_ROOT
rem                     (= <DEPS_ROOT>\preBuilds: sources are shared by all
rem                     toolchains), TC_DEPS_BASE (the MSVC root)
rem       msvc:         nothing else - DEPS_ROOT, PATH, ... stay untouched.
rem       TC_NO_COMPILER=1 (set by header-only / not-available scripts):
rem                     only DEPS_ROOT = <DEPS_ROOT>_<toolchain>; the
rem                     toolchain does not have to be installed.
rem       others:       DEPS_ROOT = <DEPS_ROOT>_<toolchain>, TC_ROOT, TC_BIN,
rem                     TC_FAMILY (gcc|clang|llvm-mingw), TC_VERSION, TC_ARCHES,
rem                     TC_ARCH_LIST (= TC_ARCHES), TC_HOST_ARCH, TC_CMAKE,
rem                     TC_NINJA, TC_RUNTIME_DLLS; PATH is prefixed with TC_BIN.
rem                     Fails (exit /b 1) with the install hint when the
rem                     toolchain is not installed / cannot run on this PC.
rem
rem   call "%SCRIPT_DIR%\toolchain.bat" :cmake_build
rem       Generic Ninja build for the non-MSVC toolchains. One build folder per
rem       arch / config / kind (single-config generator, CMAKE_BUILD_TYPE).
rem       Inputs (set by the build script):
rem         TC_LIB         library id used in messages (required)
rem         TC_SRC         folder with the top CMakeLists.txt (required)
rem         TC_OUT         output folder <DEPS_ROOT>\<lib> (required)
rem         TC_WORK        folder for _build_<tc> / _stage_<tc> (default: SRC_DIR)
rem         TC_ARGS        extra CMake arguments for every configuration;
rem                        @ARCH@ / @CONFIG@ are replaced per build
rem         TC_ARGS_LIB    extra CMake arguments for the static (lib) build
rem         TC_ARGS_DLL    extra CMake arguments for the shared (dll) build
rem         TC_KINDS       default "lib dll"
rem         TC_CONFIGS     default "Release Debug"
rem         TC_ARCH_FILTER optional list of allowed arches (e.g. "x64 arm64")
rem         TC_COLLECT_BUILD=1 also copy libraries built as sub-projects (found
rem                        in the build folder, outside CMakeFiles)
rem         TC_HDR_FALLBACK optional folder copied to <TC_OUT>\include when the
rem                        install step installs no headers
rem       Output layout (same as MSVC):
rem         <TC_OUT>\include\
rem         <TC_OUT>\<arch>\<Release|Debug>\lib\  *.a (static, no *.dll.a)
rem         <TC_OUT>\<arch>\<Release|Debug>\dll\  *.dll.a import libs + *.dll
rem                                               + toolchain runtime DLLs
rem       Toolchain runtime DLLs copied into every dll folder (if present):
rem         gcc   (ucrt64, mingw32):  libstdc++-6.dll libgcc_s_seh-1.dll
rem                                   libgcc_s_dw2-1.dll libwinpthread-1.dll
rem         clang (clang64, clangarm64, llvm-mingw): libc++.dll libunwind.dll
rem                                   libwinpthread-1.dll
rem
rem   call "%SCRIPT_DIR%\toolchain.bat" :copy_runtime "<dest folder>" <arch>
rem       Copies the toolchain runtime DLLs for <arch> into <dest folder>.
rem ============================================================================

set "_TC_DE=1"
if not "!_TC_DE!"=="1" (
    echo [ERROR] toolchain.bat must be called from a build script with EnableDelayedExpansion.
    exit /b 1
)
set "TC_TOOLS_DIR=%~dp0"
if "!TC_TOOLS_DIR:~-1!"=="\" set "TC_TOOLS_DIR=!TC_TOOLS_DIR:~0,-1!"
set "TC_ROBO=/FFT /R:1 /W:1 /NFL /NDL /NJH /NJS /NP"

if /i "%~1"==":init" goto :TcInit
if /i "%~1"==":cmake_build" goto :TcCMakeBuild
if /i "%~1"==":copy_runtime" goto :TcCopyRuntimeCmd
echo [ERROR] toolchain.bat is a helper for the build_*.bat scripts; unknown command "%~1".
echo         See docs\COMPILERS.md.
exit /b 1

rem ============================================================================
rem :init
rem ============================================================================
:TcInit
set "TC_NAME="
set "_TC_NEXT=0"
for %%A in (%*) do (
    if "!_TC_NEXT!"=="1" (
        set "TC_NAME=%%~A"
        set "_TC_NEXT=0"
    ) else if /i "%%~A"=="--toolchain" (
        set "_TC_NEXT=1"
    )
)
if "!_TC_NEXT!"=="1" (
    echo [ERROR] --toolchain needs a value: msvc, ucrt64, mingw32, clang64, clangarm64 or llvm-mingw.
    exit /b 1
)
if not defined TC_NAME if defined WXAC_TOOLCHAIN set "TC_NAME=!WXAC_TOOLCHAIN!"
if not defined TC_NAME set "TC_NAME=msvc"
set "_TC_OK=0"
for %%T in (msvc ucrt64 mingw32 clang64 clangarm64 llvm-mingw) do (
    if /i "!TC_NAME!"=="%%T" (
        set "TC_NAME=%%T"
        set "_TC_OK=1"
    )
)
if "!_TC_OK!"=="0" (
    echo [ERROR] Unknown toolchain "!TC_NAME!". Use msvc, ucrt64, mingw32, clang64, clangarm64 or llvm-mingw.
    exit /b 1
)
if not defined DEPS_ROOT (
    echo [ERROR] toolchain.bat :init needs DEPS_ROOT.
    exit /b 1
)
set "TC_SUFFIX="
set "TC_DEPS_BASE=!DEPS_ROOT!"
if not defined PREBUILDS_ROOT set "PREBUILDS_ROOT=!DEPS_ROOT!\preBuilds"
if "!PREBUILDS_ROOT:~-1!"=="\" set "PREBUILDS_ROOT=!PREBUILDS_ROOT:~0,-1!"
set "WXAC_CMAKE_PAR=--parallel"
set "WXAC_MSBUILD_PAR="
if defined WXAC_BUILD_JOBS (
    set "WXAC_CMAKE_PAR=--parallel !WXAC_BUILD_JOBS!"
    set "WXAC_MSBUILD_PAR=/p:UseMultiToolTask=true /p:EnforceProcessCountAcrossBuilds=true /p:CL_MPCount=!WXAC_BUILD_JOBS!"
)
if "!TC_NAME!"=="msvc" exit /b 0

rem ---- non-MSVC toolchain -----------------------------------------------------
set "TC_SUFFIX=_!TC_NAME!"
set "DEPS_ROOT=!TC_DEPS_BASE!_!TC_NAME!"
if "!TC_NO_COMPILER!"=="1" (
    rem header-only / not-available scripts: no compiler, CMake or Ninja needed
    echo [toolchain] !TC_NAME!: output root "!DEPS_ROOT!"
    exit /b 0
)

set "TC_INI="
if defined WXAC_TOOLCHAINS_INI set "TC_INI=!WXAC_TOOLCHAINS_INI!"
if not defined TC_INI if defined LOCALAPPDATA set "TC_INI=!LOCALAPPDATA!\wxAppCreator\toolchains.ini"
if not defined TC_INI set "TC_INI=!TC_TOOLS_DIR!\toolchains.ini"

if not exist "!TC_INI!" call :TcRunChecker
call :TcReadAll
if not "!TCI_found!!TCI_runnable!"=="11" (
    rem Maybe installed since the last check: detect again once.
    call :TcRunChecker
    call :TcReadAll
)
if not "!TCI_found!"=="1" (
    echo [ERROR] Toolchain "!TC_NAME!" is not installed ^(or was not found^).
    call :TcPrintHints
    exit /b 1
)
if not "!TCI_runnable!"=="1" (
    echo [ERROR] Toolchain "!TC_NAME!" was found at "!TCI_root!" but cannot run on this PC ^(host: !TCM_host_arch!^).
    if defined TCI_note echo         !TCI_note!
    exit /b 1
)

set "TC_ROOT=!TCI_root!"
set "TC_BIN=!TCI_bin!"
set "TC_VERSION=!TCI_version!"
set "TC_ARCHES=!TCI_arches!"
set "TC_ARCH_LIST=!TC_ARCHES!"
set "TC_HOST_ARCH=x64"
if defined TCM_host_arch set "TC_HOST_ARCH=!TCM_host_arch!"
if not defined TC_ARCHES (
    echo [ERROR] Toolchain "!TC_NAME!" has no usable target architecture ^(see check_compilers.bat^).
    exit /b 1
)

if /i "!TC_NAME!"=="ucrt64" set "TC_FAMILY=gcc"
if /i "!TC_NAME!"=="mingw32" set "TC_FAMILY=gcc"
if /i "!TC_NAME!"=="clang64" set "TC_FAMILY=clang"
if /i "!TC_NAME!"=="clangarm64" set "TC_FAMILY=clang"
if /i "!TC_NAME!"=="llvm-mingw" set "TC_FAMILY=llvm-mingw"
if "!TC_FAMILY!"=="gcc" (
    set "TC_RUNTIME_DLLS=libstdc++-6.dll libgcc_s_seh-1.dll libgcc_s_dw2-1.dll libwinpthread-1.dll"
) else (
    set "TC_RUNTIME_DLLS=libc++.dll libunwind.dll libwinpthread-1.dll"
)

rem CMake: the environment's own one (MSYS2), else the caller's, else the global one.
set "TC_CMAKE="
if defined TCI_cmake if exist "!TCI_cmake!" set "TC_CMAKE=!TCI_cmake!"
if not defined TC_CMAKE if defined CMAKE_EXE if exist "!CMAKE_EXE!" set "TC_CMAKE=!CMAKE_EXE!"
if not defined TC_CMAKE if defined TCC_path if exist "!TCC_path!" set "TC_CMAKE=!TCC_path!"
if not defined TC_CMAKE for /f "delims=" %%P in ('where cmake.exe 2^>nul') do if not defined TC_CMAKE set "TC_CMAKE=%%~fP"
if not defined TC_CMAKE (
    echo [ERROR] CMake was not found. Install it:  winget install --id Kitware.CMake -e
    exit /b 1
)
set "TC_NINJA="
if defined TCI_ninja if exist "!TCI_ninja!" set "TC_NINJA=!TCI_ninja!"
if not defined TC_NINJA if defined TCN_path if exist "!TCN_path!" set "TC_NINJA=!TCN_path!"
if not defined TC_NINJA for /f "delims=" %%P in ('where ninja.exe 2^>nul') do if not defined TC_NINJA set "TC_NINJA=%%~fP"
if not defined TC_NINJA (
    echo [ERROR] Ninja was not found. Install it:  winget install --id Ninja-build.Ninja -e
    if /i not "!TC_NAME!"=="llvm-mingw" echo         or inside MSYS2:  pacman -S --needed !TC_PKG_PREFIX!ninja
    exit /b 1
)

set "PATH=!TC_BIN!;!PATH!"
echo [toolchain] !TC_NAME! !TC_VERSION!  ^(!TC_FAMILY!, targets: !TC_ARCHES!^)
echo [toolchain] bin:   !TC_BIN!
echo [toolchain] cmake: !TC_CMAKE!
echo [toolchain] ninja: !TC_NINJA!
echo [toolchain] libraries go to: !DEPS_ROOT!
exit /b 0

:TcRunChecker
if not exist "!TC_TOOLS_DIR!\check_compilers.bat" (
    echo [ERROR] check_compilers.bat not found next to toolchain.bat.
    exit /b 1
)
echo [toolchain] Detecting compilers ^(check_compilers.bat -q^)...
call "!TC_TOOLS_DIR!\check_compilers.bat" -q -o "!TC_INI!"
exit /b 0

:TcReadAll
call :TcReadSection "!TC_NAME!" TCI
call :TcReadSection meta TCM
call :TcReadSection cmake TCC
call :TcReadSection ninja TCN
set "TC_PKG_PREFIX="
if /i "!TC_NAME!"=="ucrt64" set "TC_PKG_PREFIX=mingw-w64-ucrt-x86_64-"
if /i "!TC_NAME!"=="mingw32" set "TC_PKG_PREFIX=mingw-w64-i686-"
if /i "!TC_NAME!"=="clang64" set "TC_PKG_PREFIX=mingw-w64-clang-x86_64-"
if /i "!TC_NAME!"=="clangarm64" set "TC_PKG_PREFIX=mingw-w64-clang-aarch64-"
exit /b 0

rem :TcReadSection <section> <prefix>  ->  <prefix>_<key>=<value>
:TcReadSection
for %%K in (found runnable root bin version arches cmake ninja path note hint0 hint hint2 host_arch msys2_root crt) do set "%~2_%%K="
if not exist "!TC_INI!" exit /b 0
set "_TC_SEC="
for /f "usebackq tokens=1,* delims==" %%K in ("!TC_INI!") do (
    set "_TC_K=%%K"
    if "!_TC_K:~0,1!"=="[" (
        set "_TC_SEC=%%K"
    ) else if /i "!_TC_SEC!"=="[%~1]" (
        set "%~2_%%K=%%L"
    )
)
exit /b 0

:TcPrintHints
if defined TCI_note echo         !TCI_note!
if defined TCI_hint0 echo         !TCI_hint0!
if defined TCI_hint echo         !TCI_hint!
if defined TCI_hint2 echo         !TCI_hint2!
echo         Then run tools\check_compilers.bat. Details: docs\COMPILERS.md
exit /b 0

rem ============================================================================
rem :cmake_build
rem ============================================================================
:TcCMakeBuild
if not defined TC_LIB (
    echo [ERROR] toolchain.bat :cmake_build needs TC_LIB.
    exit /b 1
)
if not defined TC_SRC (
    echo [ERROR] toolchain.bat :cmake_build needs TC_SRC.
    exit /b 1
)
if not defined TC_OUT (
    echo [ERROR] toolchain.bat :cmake_build needs TC_OUT.
    exit /b 1
)
if not defined TC_CMAKE (
    echo [ERROR] toolchain.bat :cmake_build called before :init for a non-MSVC toolchain.
    exit /b 1
)
if not defined TC_WORK set "TC_WORK=!SRC_DIR!"
if not defined TC_WORK set "TC_WORK=!TC_SRC!"
if not defined TC_KINDS set "TC_KINDS=lib dll"
if not defined TC_CONFIGS set "TC_CONFIGS=Release Debug"
set "TC_BUILD_ROOT=!TC_WORK!\_build_!TC_NAME!"
set "TC_STAGE_ROOT=!TC_WORK!\_stage_!TC_NAME!"
set "TC_HEADERS_DONE=0"
set /a TC_DONE_COUNT=0
set "_TC_ANY_ARCH=0"

for %%A in (!TC_ARCH_LIST!) do (
    set "_TC_ALLOW=1"
    if defined TC_ARCH_FILTER (
        set "_TC_ALLOW=0"
        for %%F in (!TC_ARCH_FILTER!) do if /i "%%F"=="%%A" set "_TC_ALLOW=1"
    )
    if "!_TC_ALLOW!"=="1" (
        set "_TC_ANY_ARCH=1"
        for %%C in (!TC_CONFIGS!) do (
            for %%K in (!TC_KINDS!) do (
                call :TcBuildOne %%A %%C %%K
                if errorlevel 1 exit /b 1
            )
        )
    ) else (
        echo [INFO] !TC_LIB!: %%A skipped for !TC_NAME! ^(this library is built for !TC_ARCH_FILTER! only^).
    )
)
if "!_TC_ANY_ARCH!"=="0" (
    echo [INFO] !TC_LIB! is not available for !TC_NAME! ^(no supported architecture: library !TC_ARCH_FILTER!, toolchain !TC_ARCH_LIST!^).
    exit /b 0
)
if exist "!TC_STAGE_ROOT!\" rmdir /s /q "!TC_STAGE_ROOT!"
echo.
echo ============================================================================
echo [!TC_LIB!] !TC_DONE_COUNT! configuration^(s^) built with !TC_NAME! into:
echo   !TC_OUT!
echo ============================================================================
exit /b 0

rem :TcBuildOne <arch> <config> <kind>
:TcBuildOne
set "_A=%~1"
set "_C=%~2"
set "_K=%~3"
call :TcArchVars !_A!
if errorlevel 1 exit /b 1
set "_BD=!TC_BUILD_ROOT!\!_A!_!_C!_!_K!"
set "_SD=!TC_STAGE_ROOT!\!_A!_!_C!_!_K!"
set "_DEST=!TC_OUT!\!_A!\!_C!\!_K!"
if /i "!_K!"=="dll" (
    set "_SHARED=ON"
    set "_KARGS=!TC_ARGS_DLL!"
) else (
    set "_SHARED=OFF"
    set "_KARGS=!TC_ARGS_LIB!"
)
rem @ARCH@ / @CONFIG@ in TC_ARGS* are replaced by the current arch / config.
set "_ARGS=!TC_ARGS!"
if defined _ARGS for %%a in (!_A!) do set "_ARGS=!_ARGS:@ARCH@=%%a!"
if defined _ARGS for %%c in (!_C!) do set "_ARGS=!_ARGS:@CONFIG@=%%c!"
if defined _KARGS for %%a in (!_A!) do set "_KARGS=!_KARGS:@ARCH@=%%a!"
if defined _KARGS for %%c in (!_C!) do set "_KARGS=!_KARGS:@CONFIG@=%%c!"
set "_SDF=!_SD:\=/!"
set "_NINJAF=!TC_NINJA:\=/!"
set "_CCF=!_CC:\=/!"
set "_CXXF=!_CXX:\=/!"
set "_RCARG="
if defined _RC if exist "!_RC!" (
    set "_RCF=!_RC:\=/!"
    set "_RCARG=-DCMAKE_RC_COMPILER=!_RCF!"
)
if exist "!_BD!\CMakeCache.txt" (
    findstr /b /c:"CMAKE_GENERATOR:INTERNAL=Ninja" "!_BD!\CMakeCache.txt" >nul 2>&1
    if errorlevel 1 (
        echo [INFO] Removing incompatible CMake cache in "!_BD!"...
        rmdir /s /q "!_BD!"
    )
)
echo.
echo [!TC_LIB!] Configuring !TC_NAME! !_A! / !_C! / !_K! ^(SHARED=!_SHARED!!_CROSS_MSG!^)...
"!TC_CMAKE!" -S "!TC_SRC!" -B "!_BD!" -G Ninja ^
    -DCMAKE_MAKE_PROGRAM="!_NINJAF!" ^
    -DCMAKE_BUILD_TYPE=!_C! ^
    -DCMAKE_C_COMPILER="!_CCF!" -DCMAKE_CXX_COMPILER="!_CXXF!" !_RCARG! !_CROSS! ^
    -DBUILD_SHARED_LIBS=!_SHARED! ^
    -DCMAKE_INSTALL_PREFIX="!_SDF!" ^
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5 ^
    !_ARGS! !_KARGS! ^
    -Wno-dev
if errorlevel 1 (
    echo [ERROR] CMake configure failed for !TC_LIB! !TC_NAME! !_A! / !_C! / !_K!.
    exit /b 1
)
echo [!TC_LIB!] Building !TC_NAME! !_A! / !_C! / !_K! ...
"!TC_CMAKE!" --build "!_BD!" !WXAC_CMAKE_PAR!
if errorlevel 1 (
    echo [ERROR] CMake build failed for !TC_LIB! !TC_NAME! !_A! / !_C! / !_K!.
    exit /b 1
)
if exist "!_SD!\" rmdir /s /q "!_SD!"
"!TC_CMAKE!" --install "!_BD!" --prefix "!_SD!" >nul 2>&1
if errorlevel 1 echo [WARN] !TC_LIB!: cmake --install failed for !_A! / !_C! / !_K!; taking the files from the build folder.

if not exist "!_DEST!\" mkdir "!_DEST!"
if /i "!_K!"=="dll" (
    call :TcCopyDll
) else (
    call :TcCopyLib
)

if "!TC_HEADERS_DONE!"=="0" (
    if exist "!_SD!\include\" (
        if not exist "!TC_OUT!\include\" mkdir "!TC_OUT!\include"
        robocopy "!_SD!\include" "!TC_OUT!\include" /S !TC_ROBO! >nul
        set "TC_HEADERS_DONE=1"
    ) else if defined TC_HDR_FALLBACK if exist "!TC_HDR_FALLBACK!\" (
        if not exist "!TC_OUT!\include\" mkdir "!TC_OUT!\include"
        robocopy "!TC_HDR_FALLBACK!" "!TC_OUT!\include" /S !TC_ROBO! >nul
        set "TC_HEADERS_DONE=1"
    )
)
if exist "!_SD!\" rmdir /s /q "!_SD!"
set /a TC_DONE_COUNT+=1
exit /b 0

:TcCopyLib
set "_N=0"
if exist "!_SD!\lib\" (
    for %%F in ("!_SD!\lib\*.a") do (
        set "_FN=%%~nxF"
        if /i not "!_FN:~-6!"==".dll.a" (
            copy /y "%%~fF" "!_DEST!\" >nul
            set /a _N+=1
        )
    )
)
if "!_N!"=="0" (
    for /f "delims=" %%F in ('dir /s /b "!_BD!\*.a" 2^>nul') do (
        set "_FN=%%~nxF"
        if /i not "!_FN:~-6!"==".dll.a" (
            copy /y "%%~fF" "!_DEST!\" >nul
            set /a _N+=1
        )
    )
)
if "!TC_COLLECT_BUILD!"=="1" call :TcCollectBuild lib
if "!_N!"=="0" echo [WARN] !TC_LIB!: no static library ^(*.a^) produced for !_A! / !_C! / lib.
exit /b 0

rem :TcCollectBuild <lib|dll> - TC_COLLECT_BUILD=1: also take the libraries the
rem project builds as sub-projects (not installed), skipping CMakeFiles.
:TcCollectBuild
for /f "delims=" %%F in ('dir /s /b "!_BD!\*.a" "!_BD!\*.dll" 2^>nul') do (
    set "_FP=%%~fF"
    set "_FN=%%~nxF"
    set "_TAKE=0"
    if "!_FP:\CMakeFiles\=!"=="!_FP!" (
        if /i "%~1"=="lib" if /i not "!_FN:~-6!"==".dll.a" if /i not "!_FN:~-4!"==".dll" set "_TAKE=1"
        if /i "%~1"=="dll" if /i "!_FN:~-6!"==".dll.a" set "_TAKE=1"
        if /i "%~1"=="dll" if /i "!_FN:~-4!"==".dll" set "_TAKE=1"
    )
    if "!_TAKE!"=="1" if not exist "!_DEST!\!_FN!" (
        copy /y "%%~fF" "!_DEST!\" >nul
        set /a _N+=1
    )
)
exit /b 0

:TcCopyDll
set "_N=0"
if exist "!_SD!\lib\" (
    for %%F in ("!_SD!\lib\*.dll.a") do (
        copy /y "%%~fF" "!_DEST!\" >nul
        set /a _N+=1
    )
    for %%F in ("!_SD!\lib\*.dll") do copy /y "%%~fF" "!_DEST!\" >nul
)
if exist "!_SD!\bin\" (
    for %%F in ("!_SD!\bin\*.dll") do (
        copy /y "%%~fF" "!_DEST!\" >nul
        set /a _N+=1
    )
)
if "!_N!"=="0" (
    for /f "delims=" %%F in ('dir /s /b "!_BD!\*.dll" "!_BD!\*.dll.a" 2^>nul') do (
        copy /y "%%~fF" "!_DEST!\" >nul
        set /a _N+=1
    )
)
if "!TC_COLLECT_BUILD!"=="1" call :TcCollectBuild dll
if "!_N!"=="0" (
    echo [WARN] !TC_LIB!: no DLL / import library produced for !_A! / !_C! / dll.
    exit /b 0
)
call :TcCopyRuntime "!_DEST!" !_A!
exit /b 0

rem :TcArchVars <arch>  ->  _TRIPLE _CC _CXX _RC _RTDIR _CROSS _CROSS_MSG
:TcArchVars
set "_TRIPLE="
set "_PROC="
if /i "%~1"=="x64" (
    set "_TRIPLE=x86_64-w64-mingw32"
    set "_PROC=AMD64"
)
if /i "%~1"=="x86" (
    set "_TRIPLE=i686-w64-mingw32"
    set "_PROC=X86"
)
if /i "%~1"=="arm64" (
    set "_TRIPLE=aarch64-w64-mingw32"
    set "_PROC=ARM64"
)
if not defined _TRIPLE (
    echo [ERROR] Unknown architecture "%~1".
    exit /b 1
)
set "_CROSS="
set "_CROSS_MSG="
set "_IS_CROSS=0"
if /i "%~1"=="arm64" if /i not "!TC_HOST_ARCH!"=="arm64" set "_IS_CROSS=1"
if /i not "%~1"=="arm64" if /i "!TC_HOST_ARCH!"=="x86" if /i "%~1"=="x64" set "_IS_CROSS=1"
if "!_IS_CROSS!"=="1" (
    set "_CROSS=-DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=!_PROC!"
    rem Clang: also name the target triple, so projects that detect the
    rem architecture from CMAKE_C_COMPILER_TARGET when cross-compiling
    rem such as zlib-ng inside OpenXLSX see aarch64 instead of falling back.
    if not "!TC_FAMILY!"=="gcc" set "_CROSS=!_CROSS! -DCMAKE_C_COMPILER_TARGET=!_TRIPLE! -DCMAKE_CXX_COMPILER_TARGET=!_TRIPLE!"
    set "_CROSS_MSG=, cross-compiling for !_PROC!"
)
if /i "!TC_FAMILY!"=="llvm-mingw" (
    set "_CC=!TC_BIN!\!_TRIPLE!-clang.exe"
    set "_CXX=!TC_BIN!\!_TRIPLE!-clang++.exe"
    set "_RC=!TC_BIN!\!_TRIPLE!-windres.exe"
    set "_RTDIR=!TC_ROOT!\!_TRIPLE!\bin"
) else if /i "!TC_FAMILY!"=="gcc" (
    set "_CC=!TC_BIN!\gcc.exe"
    set "_CXX=!TC_BIN!\g++.exe"
    set "_RC=!TC_BIN!\windres.exe"
    set "_RTDIR=!TC_BIN!"
) else (
    set "_CC=!TC_BIN!\clang.exe"
    set "_CXX=!TC_BIN!\clang++.exe"
    set "_RC=!TC_BIN!\llvm-windres.exe"
    if not exist "!TC_BIN!\llvm-windres.exe" set "_RC=!TC_BIN!\windres.exe"
    set "_RTDIR=!TC_BIN!"
)
if not exist "!_CXX!" (
    echo [ERROR] Compiler not found: "!_CXX!"  ^(re-run tools\check_compilers.bat^)
    exit /b 1
)
exit /b 0

rem :TcCopyRuntime "<dest>" <arch>
:TcCopyRuntime
call :TcArchVars %~2
if errorlevel 1 exit /b 1
for %%D in (!TC_RUNTIME_DLLS!) do (
    if exist "!_RTDIR!\%%D" copy /y "!_RTDIR!\%%D" "%~1\" >nul
)
exit /b 0

:TcCopyRuntimeCmd
if not defined TC_FAMILY (
    echo [ERROR] toolchain.bat :copy_runtime called before :init for a non-MSVC toolchain.
    exit /b 1
)
call :TcCopyRuntime "%~2" %~3
exit /b !errorlevel!
