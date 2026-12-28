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

set "SRC_DIR=!PREBUILDS_ROOT!\yara"
set "OUT_DIR=!DEPS_ROOT!\yara"
set "ROBO_COMMON=/FFT /R:1 /W:1 /NFL /NDL /NJH /NJS /NP"
set "_VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "MSBUILD="
set "VS_INST="
if exist "!_VSWHERE!" for /f "usebackq delims=" %%V in (`"!_VSWHERE!" -latest -requires Microsoft.Component.MSBuild -property installationPath`) do if not defined VS_INST set "VS_INST=%%V"
if exist "!_VSWHERE!" for /f "usebackq delims=" %%M in (`"!_VSWHERE!" -latest -requires Microsoft.Component.MSBuild -find MSBuild\**\Bin\MSBuild.exe`) do if not defined MSBUILD set "MSBUILD=%%M"
if not defined MSBUILD ( echo [ERROR] MSBuild.exe not found. & exit /b 1 )

set "YARA_TOOLSET="
if defined VS_INST (
    for %%T in (v145 v143 v142) do (
        if not defined YARA_TOOLSET (
            if exist "!VS_INST!\MSBuild\Microsoft\VC\v180\Platforms\x64\PlatformToolsets\%%T\" set "YARA_TOOLSET=%%T"
            if exist "!VS_INST!\MSBuild\Microsoft\VC\v170\Platforms\x64\PlatformToolsets\%%T\" set "YARA_TOOLSET=%%T"
            if exist "!VS_INST!\MSBuild\Microsoft\VC\v160\Platforms\x64\PlatformToolsets\%%T\" set "YARA_TOOLSET=%%T"
        )
    )
)
set "TOOLSET_ARG="
if defined YARA_TOOLSET (
    echo [yara] Using PlatformToolset: !YARA_TOOLSET!
    set "TOOLSET_ARG=/p:PlatformToolset=!YARA_TOOLSET!"
)

set "OSSL_INC="
for %%D in ("!VC_OPENSSL!" "!DEPS_ROOT!\openssl") do (
    if not defined OSSL_INC if exist "%%~D\include\openssl\crypto.h" set "OSSL_INC=%%~D\include"
    if not defined OSSL_INC if exist "%%~D\x64\include\openssl\crypto.h" set "OSSL_INC=%%~D\x64\include"
)
if defined OSSL_INC (
    echo [yara] Using OpenSSL include: !OSSL_INC!
) else (
    echo [WARN] OpenSSL headers not found in VC_OPENSSL or "!DEPS_ROOT!\openssl". Build may fail if libyara requires OpenSSL.
)

set "SLN=!SRC_DIR!\windows\vs2019\yara.sln"
if not exist "!SLN!" set "SLN=!SRC_DIR!\windows\vs2017\yara.sln"
if not exist "!SLN!" ( echo [ERROR] YARA Visual Studio solution not found in "!SRC_DIR!\windows\". & exit /b 1 )
for %%D in ("!SLN!\..") do set "YARA_VCXPROJ=%%~fD\libyara\libyara.vcxproj"
if exist "!YARA_VCXPROJ!" (
    echo [yara] Patching libyara.vcxproj ^(disabling cuckoo/jansson module^)...
    set "_PS1=%TEMP%\wxac_patch_yara.ps1"
    (
        echo param^($p, $ossl^)
        echo $c = Get-Content -Raw -LiteralPath $p
        echo $c = $c -replace 'CUCKOO_MODULE;', ''
        echo $c = $c -replace '(?m^)^^.*cuckoo\.c.*(\r?\n^)?', ''
        echo $c = $c -replace 'jansson\.lib;', '' -replace 'libcrypto\.lib;', ''
        echo if ^(-not $ossl^) { $c = $c -replace 'HAVE_LIBCRYPTO;', '' -replace 'HASH_MODULE;', '' }
        echo Set-Content -LiteralPath $p -Value $c -NoNewline -Encoding UTF8
    ) > "!_PS1!"
    powershell -NoProfile -ExecutionPolicy Bypass -File "!_PS1!" "!YARA_VCXPROJ!" "!OSSL_INC!"
    del /q "!_PS1!" >nul 2>&1
    findstr /i "cuckoo.c" "!YARA_VCXPROJ!" >nul 2>&1
    if not errorlevel 1 (
        echo [ERROR] Failed to disable cuckoo.c in "!YARA_VCXPROJ!".
        exit /b 1
    )
)
for %%C in (Release Debug) do (
    set "_OLD_CL=!_CL_!"
    set "_NEW_CL="
    if /i "%%C"=="Debug" set "_NEW_CL=/Z7 /MDd"
    if defined OSSL_INC set "_NEW_CL=!_NEW_CL! /I"!OSSL_INC!""
    if defined _NEW_CL set "_CL_=!_NEW_CL!"
    "!MSBUILD!" "!SLN!" /m /nologo /v:minimal /p:Configuration=%%C /p:Platform=x64 !TOOLSET_ARG! /p:TrackFileAccess=false /t:libyara
    if errorlevel 1 (
        set "_CL_=!_OLD_CL!"
        exit /b 1
    )
    set "_CL_=!_OLD_CL!"
    set "DST=!OUT_DIR!\x64\%%C\lib"
    if not exist "!DST!\" mkdir "!DST!"
    set "_COPIED=0"
    for /f "delims=" %%F in ('dir /s /b "!SRC_DIR!\windows\libyara*.lib" 2^>nul') do (
        echo "%%~fF" | findstr /i "\\%%C\\" >nul 2>&1
        if not errorlevel 1 (
            copy /y "%%~fF" "!DST!\libyara64.lib" >nul
            set "_COPIED=1"
        )
    )
    if "!_COPIED!"=="0" (
        for /f "delims=" %%F in ('dir /s /b "!SRC_DIR!\windows\libyara*.lib" 2^>nul') do copy /y "%%~fF" "!DST!\libyara64.lib" >nul
    )
)
if not exist "!OUT_DIR!\include\" mkdir "!OUT_DIR!\include"
robocopy "!SRC_DIR!\libyara\include" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
echo [yara] Built into "!OUT_DIR!".
exit /b 0

:TcBuild
rem ============================================================================
rem MinGW / Clang toolchains (--toolchain ucrt64|mingw32|clang64|clangarm64|
rem llvm-mingw): see tools\toolchain.bat and docs\COMPILERS.md
rem ============================================================================
echo [INFO] yara is not available for !TC_NAME! ^(built with its Visual Studio solution via MSBuild; the MinGW build uses autotools and is not scripted^).
exit /b 0
