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

set "DIR_LEPT=!PREBUILDS_DIR!\leptonica"
set "URL_LEPT=https://github.com/DanBloomberg/leptonica.git"
set "DIR_TESS=!PREBUILDS_DIR!\tesseract"
set "URL_TESS=https://github.com/tesseract-ocr/tesseract.git"
set "TESSDATA_DIR=!DIR_TESS!\tessdata"
set "ENG_TRAINEDDATA=!TESSDATA_DIR!\eng.traineddata"
set "ENG_URL=https://github.com/tesseract-ocr/tessdata_fast/raw/main/eng.traineddata"

echo ============================================================================
echo  Download Tesseract OCR + Leptonica + eng.traineddata
echo  Destination: !PREBUILDS_DIR!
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

call :SyncRepo "leptonica" "!DIR_LEPT!" "!URL_LEPT!"
if errorlevel 1 exit /b 1

call :SyncRepo "tesseract" "!DIR_TESS!" "!URL_TESS!"
if errorlevel 1 exit /b 1

if not exist "!TESSDATA_DIR!\" mkdir "!TESSDATA_DIR!"
if not exist "!ENG_TRAINEDDATA!" (
    echo [tesseract] Downloading eng.traineddata ^(tessdata_fast^)...
    where curl.exe >nul 2>nul
    if not errorlevel 1 (
        curl.exe -fsSL -L "!ENG_URL!" -o "!ENG_TRAINEDDATA!"
    ) else (
        powershell -NoProfile -Command "Invoke-WebRequest -Uri '!ENG_URL!' -OutFile '!ENG_TRAINEDDATA!' -UseBasicParsing"
    )
    if errorlevel 1 (
        echo [WARN] Could not download eng.traineddata automatically.
        echo        You can place .traineddata files in "!TESSDATA_DIR!" or "<LibsRoot>\tesseract\tessdata".
    ) else (
        echo [tesseract] eng.traineddata downloaded.
    )
) else (
    echo [tesseract] eng.traineddata already present.
)

echo.
echo [tesseract] Sources ready in "!DIR_LEPT!" and "!DIR_TESS!".
exit /b 0

:SyncRepo
set "_NAME=%~1"
set "_DIR=%~2"
set "_URL=%~3"

if exist "!_DIR!\.git\" (
    set "DO_UPDATE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_UPDATE=1"
    ) else (
        set /p "_ANS=[!_NAME!] '!_DIR!' already exists. Update via git pull? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_UPDATE=1"
        if /i "!_ANS!"=="yes" set "DO_UPDATE=1"
    )
    if "!DO_UPDATE!"=="0" (
        echo [!_NAME!] Keeping existing clone at "!_DIR!".
        exit /b 0
    )
    echo [!_NAME!] Updating repository...
    git -C "!_DIR!" pull --ff-only >nul 2>&1
    if errorlevel 1 (
        echo [WARN] git pull skipped or failed ^(tag/shallow clone^) in "!_DIR!".
    ) else (
        echo [!_NAME!] Update complete.
    )
    exit /b 0
)

if exist "!_DIR!\" (
    set "DO_RECLONE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_RECLONE=1"
    ) else (
        set /p "_ANS=[!_NAME!] '!_DIR!' exists without .git. Replace it? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_RECLONE=1"
        if /i "!_ANS!"=="yes" set "DO_RECLONE=1"
    )
    if "!DO_RECLONE!"=="0" (
        echo [!_NAME!] Aborted without modifying "!_DIR!".
        exit /b 1
    )
    rmdir /s /q "!_DIR!"
)

echo [!_NAME!] Cloning !_URL! ...
git clone --depth 1 "!_URL!" "!_DIR!"
if errorlevel 1 (
    echo [ERROR] git clone failed for !_NAME!.
    exit /b 1
)
exit /b 0
