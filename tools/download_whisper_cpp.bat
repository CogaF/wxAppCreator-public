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
set "TARGET_DIR=!PREBUILDS_DIR!\whisper_cpp"
set "REPO_URL=https://github.com/ggml-org/whisper.cpp.git"

echo ============================================================================
echo  Download whisper.cpp
echo  Destination: !TARGET_DIR!
echo ============================================================================

where git >nul 2>nul
if errorlevel 1 (
    echo [ERROR] git was not found on PATH. Install Git for Windows and retry.
    exit /b 1
)

if not exist "!PREBUILDS_DIR!\" mkdir "!PREBUILDS_DIR!"
if errorlevel 1 (
    echo [ERROR] Could not create directory "!PREBUILDS_DIR!".
    exit /b 1
)

if exist "!TARGET_DIR!\.git\" (
    set "DO_UPDATE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_UPDATE=1"
    ) else (
        set /p "_ANS=[whisper_cpp] '!TARGET_DIR!' already exists. Update via git pull? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_UPDATE=1"
        if /i "!_ANS!"=="yes" set "DO_UPDATE=1"
    )
    if "!DO_UPDATE!"=="0" (
        echo [whisper_cpp] Keeping existing clone at "!TARGET_DIR!".
        goto :AfterPrimary
    )
    echo [whisper_cpp] Updating repository...
    git -C "!TARGET_DIR!" pull --ff-only >nul 2>&1
    if errorlevel 1 (
        echo [WARN] git pull skipped or failed ^(tag/shallow clone^) in "!TARGET_DIR!".
    ) else (
        echo [whisper_cpp] Update complete.
    )
    goto :AfterPrimary
)

if exist "!TARGET_DIR!\" (
    set "DO_RECLONE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_RECLONE=1"
    ) else (
        set /p "_ANS=[whisper_cpp] '!TARGET_DIR!' exists without .git. Replace it? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_RECLONE=1"
        if /i "!_ANS!"=="yes" set "DO_RECLONE=1"
    )
    if "!DO_RECLONE!"=="0" (
        echo [whisper_cpp] Aborted without modifying "!TARGET_DIR!".
        exit /b 0
    )
    rmdir /s /q "!TARGET_DIR!"
)

echo [whisper_cpp] Cloning %REPO_URL% ...
git clone --depth 1 "%REPO_URL%" "!TARGET_DIR!"
if errorlevel 1 (
    echo [ERROR] git clone failed for whisper_cpp.
    exit /b 1
)

:AfterPrimary

set "MODELS_DIR=!TARGET_DIR!\models"
set "TINY_EN_BIN=!MODELS_DIR!\ggml-tiny.en.bin"
set "TINY_EN_URL=https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-tiny.en.bin"
if not exist "!MODELS_DIR!\" mkdir "!MODELS_DIR!"
if not exist "!TINY_EN_BIN!" (
    echo [whisper_cpp] Downloading ggml-tiny.en.bin ^(~75 MB^)...
    where curl.exe >nul 2>nul
    if not errorlevel 1 (
        curl.exe -fsSL -L "!TINY_EN_URL!" -o "!TINY_EN_BIN!"
    ) else (
        powershell -NoProfile -Command "Invoke-WebRequest -Uri '!TINY_EN_URL!' -OutFile '!TINY_EN_BIN!' -UseBasicParsing"
    )
    if errorlevel 1 (
        echo [WARN] Could not download ggml-tiny.en.bin automatically.
        echo        Place ggml-*.bin models in "!MODELS_DIR!" or "<LibsRoot>\whisper_cpp\models".
    ) else (
        echo [whisper_cpp] ggml-tiny.en.bin downloaded.
    )
) else (
    echo [whisper_cpp] ggml-tiny.en.bin already present.
)

echo [whisper_cpp] Download ready at "!TARGET_DIR!".
exit /b 0
