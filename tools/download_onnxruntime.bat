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

if defined PREBUILDS_ROOT (
    set "PREBUILDS_DIR=!PREBUILDS_ROOT!"
) else (
    set "PREBUILDS_DIR=!DEPS_ROOT!\preBuilds"
)
set "TARGET_DIR=!PREBUILDS_DIR!\onnxruntime"

echo ============================================================================
echo  Download ONNX Runtime ^(Prebuilt Windows Release^)
echo  Repo:        https://github.com/microsoft/onnxruntime
echo  Destination: !TARGET_DIR!
echo ============================================================================

if not exist "!PREBUILDS_DIR!\" mkdir "!PREBUILDS_DIR!"
if exist "!TARGET_DIR!\" (
    if "!AUTO_YES!"=="0" (
        set /p "_ANS=[onnxruntime] '!TARGET_DIR!' already exists. Re-download latest release? [y/N]: "
        if /i not "!_ANS!"=="y" if /i not "!_ANS!"=="yes" exit /b 0
    )
)

powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$ErrorActionPreference='Stop'; " ^
  "$api='https://api.github.com/repos/microsoft/onnxruntime/releases?per_page=10'; " ^
  "$rels=@(Invoke-RestMethod -Uri $api -Headers @{'User-Agent'='wxAppCreator'}); " ^
  "$asset=$rels | ForEach-Object { $_.assets } | Where-Object { $_.name -match 'onnxruntime-win-x64-[0-9]+\.[0-9]+\.[0-9]+\.zip' } | Select-Object -First 1; " ^
  "if (-not $asset) { throw 'Matching Windows asset (onnxruntime-win-x64-[0-9]+\.[0-9]+\.[0-9]+\.zip) not found in releases of microsoft/onnxruntime'; }; " ^
  "$zip=Join-Path $env:TEMP ('onnxruntime_' + $asset.name); " ^
  "Write-Host ('Downloading ' + $asset.browser_download_url + ' ...'); " ^
  "Invoke-WebRequest -Uri $asset.browser_download_url -OutFile $zip -UseBasicParsing; " ^
  "$dest='!TARGET_DIR!'; " ^
  "if (Test-Path -LiteralPath $dest) { Remove-Item -LiteralPath $dest -Recurse -Force }; " ^
  "New-Item -ItemType Directory -Path $dest -Force | Out-Null; " ^
  "Expand-Archive -LiteralPath $zip -DestinationPath $dest -Force; " ^
  "Remove-Item -LiteralPath $zip -Force"

if errorlevel 1 (
    echo [ERROR] Download failed for onnxruntime.
    exit /b 1
)
echo [onnxruntime] Prebuilt release staged at "!TARGET_DIR!".
exit /b 0
