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
set "TARGET_DIR=!PREBUILDS_DIR!\skia"
set "REPO_URL=https://github.com/aseprite/skia.git"
set "REPO_BRANCH=aseprite-m124"

echo ============================================================================
echo  Download Skia (aseprite/skia source + deps)
echo  Repo:        !REPO_URL! (!REPO_BRANCH!)
echo  Destination: !TARGET_DIR!
echo ============================================================================

where git >nul 2>nul
if errorlevel 1 (
    echo [ERROR] git was not found on PATH. Install Git for Windows and retry.
    exit /b 1
)

set "PY_EXE="
where python >nul 2>nul && set "PY_EXE=python"
if not defined PY_EXE where python3 >nul 2>nul && set "PY_EXE=python3"
if not defined PY_EXE where py >nul 2>nul && set "PY_EXE=py -3"
if not defined PY_EXE (
    echo [ERROR] Python 3 was not found on PATH. Install Python 3 for tools\git-sync-deps.
    exit /b 1
)

if not exist "!PREBUILDS_DIR!\" mkdir "!PREBUILDS_DIR!"

if exist "!TARGET_DIR!\.git\" (
    set "DO_UPDATE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_UPDATE=1"
    ) else (
        set /p "_ANS=[skia] '!TARGET_DIR!' already exists. Pull latest? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_UPDATE=1"
        if /i "!_ANS!"=="yes" set "DO_UPDATE=1"
    )
    if "!DO_UPDATE!"=="1" (
        echo [skia] Updating repository...
        git -C "!TARGET_DIR!" pull --ff-only
    )
) else (
    if exist "!TARGET_DIR!\" (
        echo [skia] Replacing non-git folder "!TARGET_DIR!" with source clone...
        rmdir /s /q "!TARGET_DIR!"
    )
    echo [skia] Cloning !REPO_URL! ^(!REPO_BRANCH!^)...
    git clone --depth 1 -b "!REPO_BRANCH!" "!REPO_URL!" "!TARGET_DIR!"
    if errorlevel 1 (
        echo [ERROR] git clone failed for skia.
        exit /b 1
    )
)

pushd "!TARGET_DIR!"
set "GIT_SYNC_DEPS_SKIP_EMSDK=1"
echo [skia] Syncing third-party dependencies ^(throttled + retry on HTTP 429^)...
set "_SYNC_PY=%TEMP%\wxac_skia_sync.py"
(
    echo import importlib.machinery, importlib.util, os, shutil, sys, time
    echo from concurrent.futures import ThreadPoolExecutor
    echo loader = importlib.machinery.SourceFileLoader^('gsd', r'tools\git-sync-deps'^)
    echo spec = importlib.util.spec_from_loader^('gsd', loader^)
    echo gsd = importlib.util.module_from_spec^(spec^)
    echo loader.exec_module^(gsd^)
    echo def throttled_multithread^(fn, items^):
    echo     def run^(args^):
    echo         repo_dir = args[3]
    echo         for attempt in range^(4^):
    echo             try:
    echo                 time.sleep^(0.4^)
    echo                 return fn^(*args^)
    echo             except Exception as e:
    echo                 if attempt == 3:
    echo                     raise
    echo                 if os.path.isdir^(repo_dir^) and not os.path.isdir^(os.path.join^(repo_dir, '.git'^)^):
    echo                     shutil.rmtree^(repo_dir, ignore_errors=True^)
    echo                 wait = 10 * ^(2 ** attempt^)
    echo                 sys.stderr.write^(f'[skia] Rate-limited/retry ^({attempt+1}/3^) for {repo_dir} in {wait}s...\n'^)
    echo                 time.sleep^(wait^)
    echo     with ThreadPoolExecutor^(max_workers=2^) as ex:
    echo         for fut in [ex.submit^(run, a^) for a in items]:
    echo             fut.result^(^)
    echo gsd.multithread = throttled_multithread
    echo sys.exit^(gsd.main^([]^)^)
) > "!_SYNC_PY!"
!PY_EXE! "!_SYNC_PY!"
set "_SYNC_EC=!errorlevel!"
del /q "!_SYNC_PY!" >nul 2>&1
if not "!_SYNC_EC!"=="0" (
    popd
    echo [ERROR] tools\git-sync-deps failed for skia.
    exit /b 1
)

if not exist "!TARGET_DIR!\bin\gn.exe" if exist "!TARGET_DIR!\bin\fetch-gn" (
    echo [skia] Fetching gn...
    !PY_EXE! bin\fetch-gn
)
if not exist "!TARGET_DIR!\third_party\ninja\ninja.exe" if exist "!TARGET_DIR!\bin\fetch-ninja" (
    echo [skia] Fetching ninja...
    !PY_EXE! bin\fetch-ninja
)
popd

echo [skia] Source and dependencies ready at "!TARGET_DIR!".
exit /b 0
