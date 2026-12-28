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

set "SRC_DIR=!PREBUILDS_ROOT!\onnxruntime"
set "OUT_DIR=!DEPS_ROOT!\onnxruntime"

echo ============================================================================
echo  Stage ONNX Runtime ^(Prebuilt SDK^)
echo  Source: !SRC_DIR!
echo  Output: !OUT_DIR!
echo ============================================================================

if not exist "!SRC_DIR!\" (
    echo [ERROR] Source folder not found at "!SRC_DIR!". Run download_onnxruntime.bat first.
    exit /b 1
)

powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$ErrorActionPreference='Stop'; " ^
  "$src='!SRC_DIR!'; $out='!OUT_DIR!'; " ^
  "$sub = Get-ChildItem -LiteralPath $src -Directory; " ^
  "$root = if ($sub.Count -eq 1 -and -not (Test-Path (Join-Path $src 'include'))) { $sub[0].FullName } else { $src }; " ^
  "$incOut = Join-Path $out 'include'; $libOut = Join-Path $out 'lib'; $binOut = Join-Path $out 'bin'; " ^
  "$dllRel = Join-Path $out 'x64\Release\dll'; $dllDbg = Join-Path $out 'x64\Debug\dll'; " ^
  "$libRel = Join-Path $out 'x64\Release\lib'; $libDbg = Join-Path $out 'x64\Debug\lib'; " ^
  "New-Item -ItemType Directory -Force -Path $incOut,$libOut,$binOut,$dllRel,$dllDbg,$libRel,$libDbg | Out-Null; " ^
  "if (Test-Path (Join-Path $root 'include')) { Copy-Item (Join-Path $root 'include\*') $incOut -Recurse -Force } " ^
  "else { Get-ChildItem -LiteralPath $root -Filter '*.h*' -File | Copy-Item -Destination $incOut -Force }; " ^
  "Get-ChildItem -LiteralPath $root -Recurse -Filter '*.lib' -File | ForEach-Object { " ^
  "  Copy-Item $_.FullName $libOut -Force; Copy-Item $_.FullName $dllRel -Force; Copy-Item $_.FullName $dllDbg -Force; Copy-Item $_.FullName $libRel -Force; Copy-Item $_.FullName $libDbg -Force " ^
  "}; " ^
  "Get-ChildItem -LiteralPath $root -Recurse -Filter '*.dll' -File | ForEach-Object { " ^
  "  Copy-Item $_.FullName $binOut -Force; Copy-Item $_.FullName $dllRel -Force; Copy-Item $_.FullName $dllDbg -Force " ^
  "}"

if errorlevel 1 (
    echo [ERROR] Staging failed for onnxruntime.
    exit /b 1
)
echo [onnxruntime] Staged cleanly into "!OUT_DIR!" ^(include\onnxruntime_cxx_api.h^).
exit /b 0

:TcBuild
rem ============================================================================
rem MinGW / Clang toolchains (--toolchain ucrt64|mingw32|clang64|clangarm64|
rem llvm-mingw): see tools\toolchain.bat and docs\COMPILERS.md
rem ============================================================================
echo [INFO] onnxruntime is not available for !TC_NAME! ^(the script stages the official prebuilt MSVC binaries; ONNX Runtime has no MinGW build^).
exit /b 0
