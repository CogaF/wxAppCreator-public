@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem ============================================================================
rem check_compilers.bat
rem Detects the C/C++ toolchains wxAppCreator can build lib_dependencies with:
rem   msvc        Visual Studio / Build Tools (cl.exe)            x64 x86 [arm64]
rem   clang-cl    LLVM clang-cl (info only: needs the MSVC Build Tools licence)
rem   ucrt64      MSYS2 UCRT64     GCC  + libstdc++, UCRT           x64
rem   mingw32     MSYS2 MINGW32    GCC  + libstdc++, MSVCRT         x86
rem   clang64     MSYS2 CLANG64    Clang + libc++,   UCRT           x64
rem   clangarm64  MSYS2 CLANGARM64 Clang + libc++,   UCRT           arm64 (ARM64 hosts)
rem   llvm-mingw  Martin Storsjo's llvm-mingw (Clang + libc++)      x64 x86 arm64
rem plus CMake and Ninja on PATH. Prints a table with install hints for what is
rem missing and writes a machine-readable result file used by toolchain.bat and
rem by the wxAppCreator GUI (Dependency Doctor). See docs/COMPILERS.md.
rem
rem Result file (INI, one section per toolchain: found, root, bin, version,
rem arches, ...):
rem   %LOCALAPPDATA%\wxAppCreator\toolchains.ini
rem   (override with -o <file> or the WXAC_TOOLCHAINS_INI environment variable)
rem
rem Usage:
rem   check_compilers.bat [-q] [-o <file>]
rem     -q   quiet: write the result file only, print nothing but errors
rem
rem Search locations:
rem   MSYS2       %MSYS2_ROOT%, C:\msys64, %SystemDrive%\msys64, D:\msys64,
rem               %USERPROFILE%\msys64, uninstall entries in the registry
rem   llvm-mingw  %LLVM_MINGW_ROOT%, PATH, C:\llvm-mingw*, %SystemDrive%\llvm-mingw*,
rem               %ProgramFiles%\llvm-mingw*, %LOCALAPPDATA%\Programs\llvm-mingw*,
rem               %USERPROFILE%\llvm-mingw*, WinGet packages folder
rem ============================================================================

set "QUIET=0"
set "INI_OUT="
set "_NEXT_OUT=0"
for %%A in (%*) do (
    if "!_NEXT_OUT!"=="1" (
        set "INI_OUT=%%~fA"
        set "_NEXT_OUT=0"
    ) else if /i "%%~A"=="-q" (
        set "QUIET=1"
    ) else if /i "%%~A"=="/q" (
        set "QUIET=1"
    ) else if /i "%%~A"=="--quiet" (
        set "QUIET=1"
    ) else if /i "%%~A"=="-o" (
        set "_NEXT_OUT=1"
    )
)
if not defined INI_OUT if defined WXAC_TOOLCHAINS_INI set "INI_OUT=!WXAC_TOOLCHAINS_INI!"
if not defined INI_OUT if defined LOCALAPPDATA set "INI_OUT=!LOCALAPPDATA!\wxAppCreator\toolchains.ini"
if not defined INI_OUT set "INI_OUT=%~dp0toolchains.ini"
for %%I in ("!INI_OUT!") do set "INI_DIR=%%~dpI"
if not exist "!INI_DIR!" mkdir "!INI_DIR!" >nul 2>&1

rem ---- host architecture (the registry value is the native one, also under emulation)
set "_PA=!PROCESSOR_ARCHITECTURE!"
if defined PROCESSOR_ARCHITEW6432 set "_PA=!PROCESSOR_ARCHITEW6432!"
for /f "tokens=2,*" %%X in ('reg query "HKLM\SYSTEM\CurrentControlSet\Control\Session Manager\Environment" /v PROCESSOR_ARCHITECTURE 2^>nul ^| findstr /i "REG_"') do set "_PA=%%Y"
set "HOST_ARCH=x64"
if /i "!_PA!"=="ARM64" set "HOST_ARCH=arm64"
if /i "!_PA!"=="x86" set "HOST_ARCH=x86"

call :DetectMsvc
call :DetectClangCl
call :DetectMsys2
call :CheckMsysEnv ucrt64     gcc.exe   g++.exe     -dumpfullversion x64   mingw-w64-ucrt-x86_64
call :CheckMsysEnv mingw32    gcc.exe   g++.exe     -dumpfullversion x86   mingw-w64-i686
call :CheckMsysEnv clang64    clang.exe clang++.exe -dumpversion     x64   mingw-w64-clang-x86_64
call :CheckMsysEnv clangarm64 clang.exe clang++.exe -dumpversion     arm64 mingw-w64-clang-aarch64
call :DetectLlvmMingw
call :DetectCMakeNinja

call :WriteIni
if errorlevel 1 exit /b 1

if "!QUIET!"=="1" exit /b 0

echo ============================================================================
echo  wxAppCreator - compiler / toolchain check   ^(host: !HOST_ARCH!^)
echo ============================================================================
echo.
echo Toolchain    ^| Status    ^| Version          ^| Targets        ^| Path
echo -------------+-----------+------------------+----------------+----------------------------------
for %%T in (msvc clang-cl ucrt64 mingw32 clang64 clangarm64 llvm-mingw cmake ninja) do call :PrintRow %%T
echo.
for %%T in (msvc clang-cl ucrt64 mingw32 clang64 clangarm64 llvm-mingw cmake ninja) do (
    if defined R_%%T_note echo [NOTE] %%T: !R_%%T_note!
)
echo.
set "_ANY_MISSING=0"
for %%T in (msvc ucrt64 mingw32 clang64 clangarm64 llvm-mingw cmake ninja) do (
    if not "!R_%%T_found!"=="1" set "_ANY_MISSING=1"
    if defined R_%%T_extra set "_ANY_MISSING=1"
)
if "!_ANY_MISSING!"=="1" (
    echo ============================================================================
    echo  How to install what is missing  ^(details: docs\COMPILERS.md^)
    echo ============================================================================
    for %%T in (msvc ucrt64 mingw32 clang64 clangarm64 llvm-mingw cmake ninja) do call :PrintHints %%T
)
echo.
echo Result file: !INI_OUT!
exit /b 0

rem ============================================================================
rem Detection
rem ============================================================================

:DetectMsvc
call :Reset msvc
set "R_msvc_cc=cl.exe"
set "R_msvc_cxx=cl.exe"
set "R_msvc_hint=winget install --id Microsoft.VisualStudio.2022.BuildTools -e --override "--add Microsoft.VisualStudio.Workload.VCTools --includeRecommended --passive""
set "R_msvc_hint2=https://visualstudio.microsoft.com/downloads/  (Community/Professional/Enterprise or Build Tools; licence terms apply)"
set "_VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "!_VSWHERE!" exit /b 0
set "_VSI="
for /f "usebackq delims=" %%V in (`"!_VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2^>nul`) do set "_VSI=%%V"
if not defined _VSI exit /b 0
set "R_msvc_root=!_VSI!"
for /f "usebackq delims=" %%V in (`"!_VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property catalog_productDisplayVersion 2^>nul`) do set "R_msvc_version=%%V"
for /f "usebackq delims=" %%V in (`"!_VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property displayName 2^>nul`) do set "R_msvc_product=%%V"
set "_VCTV="
if exist "!_VSI!\VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt" (
    for /f "usebackq delims=" %%V in ("!_VSI!\VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt") do set "_VCTV=%%V"
)
set "_HOSTDIR=Hostx64\x64"
if /i "!HOST_ARCH!"=="arm64" set "_HOSTDIR=Hostarm64\arm64"
if /i "!HOST_ARCH!"=="x86" set "_HOSTDIR=Hostx86\x86"
if defined _VCTV (
    set "R_msvc_toolset=!_VCTV!"
    set "R_msvc_bin=!_VSI!\VC\Tools\MSVC\!_VCTV!\bin\!_HOSTDIR!"
    if not exist "!R_msvc_bin!\cl.exe" set "R_msvc_bin=!_VSI!\VC\Tools\MSVC\!_VCTV!\bin\Hostx64\x64"
)
if not defined R_msvc_bin exit /b 0
if not exist "!R_msvc_bin!\cl.exe" exit /b 0
set "R_msvc_found=1"
set "R_msvc_runnable=1"
set "R_msvc_arches=x64 x86"
set "_ARM="
for /f "usebackq delims=" %%V in (`"!_VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.ARM64 -property installationPath 2^>nul`) do set "_ARM=%%V"
if defined _ARM set "R_msvc_arches=x64 x86 arm64"
if defined R_msvc_product set "R_msvc_note=!R_msvc_product! !R_msvc_version!, MSVC toolset !R_msvc_toolset!"
exit /b 0

:DetectClangCl
call :Reset clang-cl
set "R_clang-cl_cc=clang-cl.exe"
set "R_clang-cl_cxx=clang-cl.exe"
set "_CL="
if defined R_msvc_root (
    if /i "!HOST_ARCH!"=="arm64" (
        if exist "!R_msvc_root!\VC\Tools\Llvm\ARM64\bin\clang-cl.exe" set "_CL=!R_msvc_root!\VC\Tools\Llvm\ARM64\bin\clang-cl.exe"
    )
    if not defined _CL if exist "!R_msvc_root!\VC\Tools\Llvm\x64\bin\clang-cl.exe" set "_CL=!R_msvc_root!\VC\Tools\Llvm\x64\bin\clang-cl.exe"
)
if not defined _CL if exist "!ProgramFiles!\LLVM\bin\clang-cl.exe" set "_CL=!ProgramFiles!\LLVM\bin\clang-cl.exe"
if not defined _CL for /f "delims=" %%P in ('where clang-cl.exe 2^>nul') do if not defined _CL set "_CL=%%~fP"
if not defined _CL exit /b 0
for %%P in ("!_CL!") do set "R_clang-cl_bin=%%~dpP"
if "!R_clang-cl_bin:~-1!"=="\" set "R_clang-cl_bin=!R_clang-cl_bin:~0,-1!"
set "R_clang-cl_root=!R_clang-cl_bin!"
set "R_clang-cl_found=1"
set "R_clang-cl_info=1"
set "R_clang-cl_arches=x64 x86 arm64"
set "_LINE="
for /f "delims=" %%V in ('call "!_CL!" --version 2^>nul ^| findstr /c:"clang version"') do if not defined _LINE set "_LINE=%%V"
if defined _LINE (
    set "_LINE=!_LINE:*version =!"
    for /f "tokens=1" %%V in ("!_LINE!") do set "R_clang-cl_version=%%V"
)
if defined R_clang-cl_version set "R_clang-cl_runnable=1"
set "R_clang-cl_note=found, but it uses the MSVC headers/libraries, so it needs the MSVC Build Tools licence; not offered as a separate toolchain"
exit /b 0

:DetectMsys2
set "MSYS2_DIR="
if defined MSYS2_ROOT call :TryMsys2 "!MSYS2_ROOT!"
if not defined MSYS2_DIR call :TryMsys2 "C:\msys64"
if not defined MSYS2_DIR call :TryMsys2 "!SystemDrive!\msys64"
if not defined MSYS2_DIR call :TryMsys2 "D:\msys64"
if not defined MSYS2_DIR call :TryMsys2 "!USERPROFILE!\msys64"
if not defined MSYS2_DIR (
    for %%K in ("HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall" "HKLM\Software\Microsoft\Windows\CurrentVersion\Uninstall") do (
        for /f "tokens=2,*" %%X in ('reg query "%%~K" /s /v InstallLocation 2^>nul ^| findstr /i "msys"') do (
            if not defined MSYS2_DIR call :TryMsys2 "%%Y"
        )
    )
)
exit /b 0

:TryMsys2
set "_M=%~1"
if not defined _M exit /b 0
if "!_M:~-1!"=="\" set "_M=!_M:~0,-1!"
if exist "!_M!\usr\bin\bash.exe" set "MSYS2_DIR=!_M!"
exit /b 0

rem :CheckMsysEnv <env> <cc> <cxx> <version-flag> <arch> <pacman-prefix>
:CheckMsysEnv
set "_E=%~1"
call :Reset !_E!
set "R_%~1_cc=%~2"
set "R_%~1_cxx=%~3"
set "_PFX=%~6"
set "_BASH=C:\msys64\usr\bin\bash.exe"
if defined MSYS2_DIR set "_BASH=!MSYS2_DIR!\usr\bin\bash.exe"
set "_PKGS=!_PFX!-toolchain !_PFX!-cmake !_PFX!-ninja"
if /i "!_E!"=="mingw32" set "_PKGS=!_PFX!-toolchain !_PFX!-ninja"
set "R_%~1_hint="!_BASH!" -lc "pacman -S --needed --noconfirm !_PKGS!""
if /i "!_E!"=="mingw32" set "R_%~1_hint2=MSYS2 has no CMake package for MINGW32: install Kitware CMake with  winget install --id Kitware.CMake -e"
if not defined MSYS2_DIR (
    set "R_%~1_hint0=winget install --id MSYS2.MSYS2 -e   or the installer from https://www.msys2.org/ - then:"
    exit /b 0
)
set "_D=!MSYS2_DIR!\!_E!"
set "_B=!_D!\bin"
set "R_%~1_root=!_D!"
set "R_%~1_bin=!_B!"
if not exist "!_B!\%~3" exit /b 0
set "R_%~1_found=1"
set "R_%~1_arches=%~5"
set "R_%~1_runnable=1"
if /i "%~5"=="arm64" if /i not "!HOST_ARCH!"=="arm64" set "R_%~1_runnable=0"
if "!R_%~1_runnable!"=="1" (
    for /f "delims=" %%V in ('call "!_B!\%~2" %~4 2^>nul') do if not defined R_%~1_version set "R_%~1_version=%%V"
    if not defined R_%~1_version set "R_%~1_runnable=0"
)
if "!R_%~1_runnable!"=="0" (
    if /i "%~5"=="arm64" (
        set "R_%~1_note=installed, but CLANGARM64 tools are native ARM64 binaries and run only on ARM64 Windows; on x64 use llvm-mingw to cross-compile arm64"
    ) else (
        set "R_%~1_note=installed, but "%~2" did not run - update the environment with pacman -Syu"
    )
)
if exist "!_B!\cmake.exe" set "R_%~1_cmake=!_B!\cmake.exe"
if exist "!_B!\ninja.exe" set "R_%~1_ninja=!_B!\ninja.exe"
set "_X="
if /i not "!_E!"=="mingw32" if not defined R_%~1_cmake set "_X=!_X! !_PFX!-cmake"
if not defined R_%~1_ninja set "_X=!_X! !_PFX!-ninja"
if defined _X set "R_%~1_extra="!_BASH!" -lc "pacman -S --needed --noconfirm!_X!"   (optional - the global CMake/Ninja are used otherwise)"
exit /b 0

:DetectLlvmMingw
call :Reset llvm-mingw
set "R_llvm-mingw_cc=<triple>-clang.exe"
set "R_llvm-mingw_cxx=<triple>-clang++.exe"
set "R_llvm-mingw_hint=winget install --id MartinStorsjo.LLVM-MinGW.UCRT -e"
set "R_llvm-mingw_hint2=or unzip llvm-mingw-<date>-ucrt-x86_64.zip (ARM64 hosts: -ucrt-aarch64.zip) from https://github.com/mstorsjo/llvm-mingw/releases to C:\llvm-mingw and set LLVM_MINGW_ROOT"
set "LM_DIR="
if defined LLVM_MINGW_ROOT call :TryLlvmMingw "!LLVM_MINGW_ROOT!"
if not defined LM_DIR (
    for %%E in (x86_64-w64-mingw32-clang.exe aarch64-w64-mingw32-clang.exe i686-w64-mingw32-clang.exe) do (
        if not defined LM_DIR for /f "delims=" %%P in ('where %%E 2^>nul') do (
            if not defined LM_DIR call :TryLlvmMingw "%%~dpP.."
        )
    )
)
if not defined LM_DIR for /d %%D in ("C:\llvm-mingw*" "!SystemDrive!\llvm-mingw*" "!ProgramFiles!\llvm-mingw*" "!LOCALAPPDATA!\Programs\llvm-mingw*" "!USERPROFILE!\llvm-mingw*") do (
    if not defined LM_DIR call :TryLlvmMingw "%%~fD"
)
if not defined LM_DIR if defined LOCALAPPDATA (
    for /d %%P in ("!LOCALAPPDATA!\Microsoft\WinGet\Packages\MartinStorsjo.LLVM-MinGW*") do (
        for /d %%D in ("%%~fP\llvm-mingw*") do if not defined LM_DIR call :TryLlvmMingw "%%~fD"
    )
)
if not defined LM_DIR exit /b 0
set "R_llvm-mingw_found=1"
set "R_llvm-mingw_root=!LM_DIR!"
set "R_llvm-mingw_bin=!LM_DIR!\bin"
for %%P in ("!LM_DIR!") do set "R_llvm-mingw_release=%%~nxP"
set "R_llvm-mingw_crt=ucrt"
if /i not "!R_llvm-mingw_release:msvcrt=!"=="!R_llvm-mingw_release!" set "R_llvm-mingw_crt=msvcrt"
set "_A="
if exist "!LM_DIR!\bin\x86_64-w64-mingw32-clang++.exe" if exist "!LM_DIR!\x86_64-w64-mingw32\" set "_A=!_A! x64"
if exist "!LM_DIR!\bin\i686-w64-mingw32-clang++.exe" if exist "!LM_DIR!\i686-w64-mingw32\" set "_A=!_A! x86"
if exist "!LM_DIR!\bin\aarch64-w64-mingw32-clang++.exe" if exist "!LM_DIR!\aarch64-w64-mingw32\" set "_A=!_A! arm64"
if defined _A set "R_llvm-mingw_arches=!_A:~1!"
for /f "delims=" %%V in ('call "!LM_DIR!\bin\clang.exe" -dumpversion 2^>nul') do if not defined R_llvm-mingw_version set "R_llvm-mingw_version=%%V"
if defined R_llvm-mingw_version (
    set "R_llvm-mingw_runnable=1"
) else (
    set "R_llvm-mingw_note=found, but clang.exe did not run - this zip is probably for another host CPU (use -x86_64.zip on x64, -aarch64.zip on ARM64)"
)
if /i "!R_llvm-mingw_crt!"=="msvcrt" set "R_llvm-mingw_note=!R_llvm-mingw_note! msvcrt variant found; the ucrt variant is recommended"
exit /b 0

:TryLlvmMingw
set "_L=%~f1"
if not defined _L exit /b 0
if "!_L:~-1!"=="\" set "_L=!_L:~0,-1!"
if not exist "!_L!\bin\clang.exe" exit /b 0
if exist "!_L!\bin\x86_64-w64-mingw32-clang.exe" set "LM_DIR=!_L!"
if exist "!_L!\bin\aarch64-w64-mingw32-clang.exe" set "LM_DIR=!_L!"
if exist "!_L!\bin\i686-w64-mingw32-clang.exe" set "LM_DIR=!_L!"
exit /b 0

:DetectCMakeNinja
call :Reset cmake
call :Reset ninja
set "R_cmake_hint=winget install --id Kitware.CMake -e"
set "R_cmake_hint2=https://cmake.org/download/  (Visual Studio also ships one; MSYS2 environments have <prefix>-cmake)"
set "R_ninja_hint=winget install --id Ninja-build.Ninja -e"
set "R_ninja_hint2=https://github.com/ninja-build/ninja/releases  (Visual Studio also ships one; MSYS2 environments have <prefix>-ninja)"
set "_C="
for /f "delims=" %%P in ('where cmake.exe 2^>nul') do if not defined _C set "_C=%%~fP"
if not defined _C if exist "!ProgramFiles!\CMake\bin\cmake.exe" set "_C=!ProgramFiles!\CMake\bin\cmake.exe"
if not defined _C if defined R_msvc_root if exist "!R_msvc_root!\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" set "_C=!R_msvc_root!\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if defined _C (
    set "R_cmake_found=1"
    set "R_cmake_runnable=1"
    set "R_cmake_path=!_C!"
    for %%P in ("!_C!") do set "R_cmake_bin=%%~dpP"
    for /f "tokens=3" %%V in ('call "!_C!" --version 2^>nul ^| findstr /b /c:"cmake version"') do set "R_cmake_version=%%V"
)
set "_N="
for /f "delims=" %%P in ('where ninja.exe 2^>nul') do if not defined _N set "_N=%%~fP"
if not defined _N if defined R_msvc_root if exist "!R_msvc_root!\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe" set "_N=!R_msvc_root!\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
if defined _N (
    set "R_ninja_found=1"
    set "R_ninja_runnable=1"
    set "R_ninja_path=!_N!"
    for %%P in ("!_N!") do set "R_ninja_bin=%%~dpP"
    for /f "delims=" %%V in ('call "!_N!" --version 2^>nul') do if not defined R_ninja_version set "R_ninja_version=%%V"
)
for %%T in (cmake ninja) do (
    if defined R_%%T_bin if "!R_%%T_bin:~-1!"=="\" set "R_%%T_bin=!R_%%T_bin:~0,-1!"
    if defined R_%%T_bin set "R_%%T_root=!R_%%T_bin!"
)
exit /b 0

:Reset
for %%K in (found root bin version arches runnable cc cxx cmake ninja path note hint0 hint hint2 extra info release crt product toolset) do set "R_%~1_%%K="
set "R_%~1_found=0"
set "R_%~1_runnable=0"
exit /b 0

rem ============================================================================
rem Output
rem ============================================================================

:WriteIni
set "_TMP=!INI_OUT!.tmp"
> "!_TMP!" echo ; wxAppCreator toolchain check - written by tools\check_compilers.bat
if errorlevel 1 (
    echo [ERROR] Cannot write "!_TMP!".
    exit /b 1
)
>>"!_TMP!" echo ; Re-run check_compilers.bat after installing or removing a compiler.
>>"!_TMP!" echo [meta]
>>"!_TMP!" echo generated=!DATE! !TIME!
>>"!_TMP!" echo host_arch=!HOST_ARCH!
>>"!_TMP!" echo msys2_root=!MSYS2_DIR!
>>"!_TMP!" echo toolchains=msvc ucrt64 mingw32 clang64 clangarm64 llvm-mingw
for %%T in (msvc clang-cl ucrt64 mingw32 clang64 clangarm64 llvm-mingw cmake ninja) do call :WriteSection %%T
move /y "!_TMP!" "!INI_OUT!" >nul
if errorlevel 1 (
    echo [ERROR] Cannot write "!INI_OUT!".
    exit /b 1
)
exit /b 0

:WriteSection
>>"!_TMP!" echo.
>>"!_TMP!" echo [%~1]
for %%K in (found runnable root bin version arches cc cxx cmake ninja path release crt product toolset info note hint0 hint hint2 extra) do (
    if defined R_%~1_%%K (>>"!_TMP!" echo %%K=!R_%~1_%%K!)
)
exit /b 0

:PrintRow
set "_ST=missing"
if "!R_%~1_found!"=="1" set "_ST=FOUND"
if "!R_%~1_found!"=="1" if "!R_%~1_runnable!"=="0" set "_ST=NOT USABLE"
if "!R_%~1_info!"=="1" set "_ST=info only"
set "_P=!R_%~1_root!"
if defined R_%~1_path set "_P=!R_%~1_path!"
if not "!R_%~1_found!"=="1" set "_P=-"
set "_C1=%~1             "
set "_C2=!_ST!          "
set "_C3=!R_%~1_version!                  "
set "_C4=!R_%~1_arches!                "
echo !_C1:~0,12! ^| !_C2:~0,9! ^| !_C3:~0,16! ^| !_C4:~0,14! ^| !_P!
set "_EX="
if defined R_%~1_cmake set "_EX=cmake"
if defined R_%~1_ninja set "_EX=!_EX! ninja"
if "!R_%~1_found!"=="1" if /i not "%~1"=="msvc" if /i not "%~1"=="clang-cl" if /i not "%~1"=="llvm-mingw" if /i not "%~1"=="cmake" if /i not "%~1"=="ninja" (
    if not defined _EX set "_EX=none"
    echo              ^|           ^|   own cmake/ninja: !_EX!
)
exit /b 0

:PrintHints
set "_SHOW=0"
if not "!R_%~1_found!"=="1" set "_SHOW=1"
if "!_SHOW!"=="0" (
    if defined R_%~1_extra (
        echo.
        echo [%~1] installed; optional extra packages:
        echo     !R_%~1_extra!
    )
    exit /b 0
)
echo.
echo [%~1] missing:
if defined R_%~1_hint0 echo     !R_%~1_hint0!
if defined R_%~1_hint echo     !R_%~1_hint!
if defined R_%~1_hint2 echo     !R_%~1_hint2!
if /i "%~1"=="clangarm64" echo     note: CLANGARM64 runs only on ARM64 Windows 11 hosts; from x64 use llvm-mingw to build arm64.
exit /b 0
