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

set "SRC_LEPT=!PREBUILDS_ROOT!\leptonica"
set "SRC_TESS=!PREBUILDS_ROOT!\tesseract"
set "BUILD_ROOT=!SRC_TESS!\_build"
set "STAGE_ROOT=!SRC_TESS!\_stage"
set "OUT_DIR=!DEPS_ROOT!\tesseract"
set "ROBO_COMMON=/FFT /R:1 /W:1 /NFL /NDL /NJH /NJS /NP"

echo ============================================================================
echo  Build Tesseract OCR + Leptonica
echo  Leptonica src: !SRC_LEPT!
echo  Tesseract src: !SRC_TESS!
echo  Output:        !OUT_DIR!
echo ============================================================================

if not exist "!SRC_LEPT!\CMakeLists.txt" (
    echo [ERROR] Leptonica repository not found at "!SRC_LEPT!".
    echo         Run download_tesseract.bat first.
    exit /b 1
)
if not exist "!SRC_TESS!\CMakeLists.txt" (
    echo [ERROR] Tesseract repository not found at "!SRC_TESS!".
    echo         Run download_tesseract.bat first.
    exit /b 1
)

call :FindCMake
if not defined CMAKE_EXE (
    echo [ERROR] cmake.exe not found on PATH or inside Visual Studio / Program Files.
    exit /b 1
)
echo [tesseract] Using CMake: "!CMAKE_EXE!"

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

for %%A in (x64 x86) do (
    if /i "%%A"=="x64" (
        set "CMAKE_ARCH=x64"
    ) else (
        set "CMAKE_ARCH=Win32"
    )
    for %%K in (lib dll) do (
        if /i "%%K"=="lib" (
            set "SHARED_FLAG=OFF"
        ) else (
            set "SHARED_FLAG=ON"
        )

        set "BDIR_LEPT=!BUILD_ROOT!\lept_%%A_%%K"
        set "BDIR_TESS=!BUILD_ROOT!\tess_%%A_%%K"

        echo.
        echo [leptonica] Configuring %%A / %%K ^(BUILD_SHARED_LIBS=!SHARED_FLAG!^)...
        if exist "!BDIR_LEPT!\CMakeCache.txt" (
            findstr /b /c:"CMAKE_GENERATOR:INTERNAL=Visual Studio" "!BDIR_LEPT!\CMakeCache.txt" >nul 2>&1
            if errorlevel 1 rmdir /s /q "!BDIR_LEPT!"
        )
        "!CMAKE_EXE!" -S "!SRC_LEPT!" -B "!BDIR_LEPT!" -A !CMAKE_ARCH! ^
            -DBUILD_SHARED_LIBS=!SHARED_FLAG! ^
            -DBUILD_PROG=OFF ^
            -DSW_BUILD=OFF ^
            -DENABLE_ZLIB=OFF ^
            -DENABLE_PNG=OFF ^
            -DENABLE_GIF=OFF ^
            -DENABLE_JPEG=OFF ^
            -DENABLE_TIFF=OFF ^
            -DENABLE_WEBP=OFF ^
            -DENABLE_OPENJPEG=OFF ^
            -DCMAKE_POLICY_DEFAULT_CMP0091=NEW ^
            -DCMAKE_MSVC_RUNTIME_LIBRARY="MultiThreaded$<$<CONFIG:Debug>:Debug>DLL"
        if errorlevel 1 (
            echo [ERROR] CMake configure failed for leptonica %%A / %%K.
            exit /b 1
        )

        for %%C in (Release Debug) do (
            set "_OLD_CL=!_CL_!"
            if /i "%%C"=="Debug" set "_CL_=/Z7"

            echo [leptonica] Building %%A / %%C / %%K ...
            "!CMAKE_EXE!" --build "!BDIR_LEPT!" --config %%C !WXAC_CMAKE_PAR! -- /p:TrackFileAccess=false !WXAC_MSBUILD_PAR!
            if errorlevel 1 (
                set "_CL_=!_OLD_CL!"
                echo [ERROR] CMake build failed for leptonica %%A / %%C / %%K.
                exit /b 1
            )

            set "SDIR_LEPT=!STAGE_ROOT!\lept_%%A_%%C_%%K"
            if exist "!SDIR_LEPT!\" rmdir /s /q "!SDIR_LEPT!"
            "!CMAKE_EXE!" --install "!BDIR_LEPT!" --config %%C --prefix "!SDIR_LEPT!" >nul
            if errorlevel 1 (
                set "_CL_=!_OLD_CL!"
                echo [ERROR] CMake install failed for leptonica %%A / %%C / %%K.
                exit /b 1
            )

            set "SDIR_LEPT_FWD=!SDIR_LEPT:\=/!"

            echo [tesseract] Configuring %%A / %%C / %%K ...
            if exist "!BDIR_TESS!\CMakeCache.txt" (
                findstr /b /c:"CMAKE_GENERATOR:INTERNAL=Visual Studio" "!BDIR_TESS!\CMakeCache.txt" >nul 2>&1
                if errorlevel 1 rmdir /s /q "!BDIR_TESS!"
            )
            "!CMAKE_EXE!" -S "!SRC_TESS!" -B "!BDIR_TESS!" -A !CMAKE_ARCH! ^
                -DBUILD_SHARED_LIBS=!SHARED_FLAG! ^
                -DBUILD_TRAINING_TOOLS=OFF ^
                -DBUILD_TESTS=OFF ^
                -DSW_BUILD=OFF ^
                -DENABLE_LTO=OFF ^
                -DDISABLE_CURL=ON ^
                -DDISABLE_ARCHIVE=ON ^
                -DUSE_SYSTEM_ICU=OFF ^
                -DCMAKE_PREFIX_PATH="!SDIR_LEPT_FWD!" ^
                -DLeptonica_DIR="!SDIR_LEPT_FWD!/lib/cmake/leptonica" ^
                -DCMAKE_POLICY_DEFAULT_CMP0091=NEW ^
                -DCMAKE_MSVC_RUNTIME_LIBRARY="MultiThreaded$<$<CONFIG:Debug>:Debug>DLL"
            if errorlevel 1 (
                set "_CL_=!_OLD_CL!"
                echo [ERROR] CMake configure failed for tesseract %%A / %%C / %%K.
                exit /b 1
            )

            echo [tesseract] Building %%A / %%C / %%K ...
            "!CMAKE_EXE!" --build "!BDIR_TESS!" --config %%C !WXAC_CMAKE_PAR! -- /p:TrackFileAccess=false !WXAC_MSBUILD_PAR!
            if errorlevel 1 (
                set "_CL_=!_OLD_CL!"
                echo [ERROR] CMake build failed for tesseract %%A / %%C / %%K.
                exit /b 1
            )
            set "_CL_=!_OLD_CL!"

            set "SDIR_TESS=!STAGE_ROOT!\tess_%%A_%%C_%%K"
            if exist "!SDIR_TESS!\" rmdir /s /q "!SDIR_TESS!"
            "!CMAKE_EXE!" --install "!BDIR_TESS!" --config %%C --prefix "!SDIR_TESS!" >nul
            if errorlevel 1 (
                echo [ERROR] CMake install failed for tesseract %%A / %%C / %%K.
                exit /b 1
            )

            set "DEST_BIN=!OUT_DIR!\%%A\%%C\%%K"
            if not exist "!DEST_BIN!\" mkdir "!DEST_BIN!"

            for %%S in ("!SDIR_LEPT!" "!SDIR_TESS!") do (
                if exist "%%~S\lib\" (
                    for /f "delims=" %%F in ('dir /s /b "%%~S\lib\*.lib" "%%~S\lib\*.a" 2^>nul') do (
                        set "_STEM=%%~nF"
                        if /i "!_STEM:~-4!"==".dll" set "_STEM=!_STEM:~0,-4!"
                        copy /y "%%~fF" "!DEST_BIN!\!_STEM!.lib" >nul
                    )
                )
                if /i "%%K"=="dll" if exist "%%~S\bin\" (
                    robocopy "%%~S\bin" "!DEST_BIN!" *.dll /S %ROBO_COMMON% >nul
                )
            )

            if "!HEADERS_DONE!"=="0" (
                if not exist "!OUT_DIR!\include\" mkdir "!OUT_DIR!\include"
                if exist "!SDIR_LEPT!\include\" robocopy "!SDIR_LEPT!\include" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
                if exist "!SDIR_TESS!\include\" robocopy "!SDIR_TESS!\include" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
                set "HEADERS_DONE=1"
            )

            if exist "!SDIR_LEPT!\" rmdir /s /q "!SDIR_LEPT!"
            if exist "!SDIR_TESS!\" rmdir /s /q "!SDIR_TESS!"
        )
    )
)

if exist "!SRC_TESS!\tessdata\eng.traineddata" (
    if not exist "!OUT_DIR!\tessdata\" mkdir "!OUT_DIR!\tessdata"
    copy /y "!SRC_TESS!\tessdata\eng.traineddata" "!OUT_DIR!\tessdata\eng.traineddata" >nul
)

if exist "!STAGE_ROOT!\" rmdir /s /q "!STAGE_ROOT!"
echo.
echo [tesseract] Build completed into "!OUT_DIR!".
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
set "TC_LIB=leptonica"
set "TC_SRC=!SRC_LEPT!"
set "TC_OUT=!OUT_DIR!"
set "TC_ARGS=-DBUILD_PROG=OFF -DSW_BUILD=OFF -DENABLE_ZLIB=OFF -DENABLE_PNG=OFF -DENABLE_GIF=OFF -DENABLE_JPEG=OFF -DENABLE_TIFF=OFF -DENABLE_WEBP=OFF -DENABLE_OPENJPEG=OFF"
set "TC_ARGS_LIB=-DBUILD_SHARED_LIBS=OFF"
set "TC_ARGS_DLL=-DBUILD_SHARED_LIBS=ON"
set "TC_ARCH_FILTER="
call "%~dp0toolchain.bat" :cmake_build
if errorlevel 1 exit /b 1

set "OUT_DIR_FWD=!OUT_DIR:\=/!"
set "TC_LIB=tesseract"
set "TC_SRC=!SRC_TESS!"
set "TC_OUT=!OUT_DIR!"
set "TC_ARGS=-DBUILD_TRAINING_TOOLS=OFF -DBUILD_TESTS=OFF -DSW_BUILD=OFF -DENABLE_LTO=OFF -DDISABLE_CURL=ON -DDISABLE_ARCHIVE=ON -DUSE_SYSTEM_ICU=OFF -DCMAKE_PREFIX_PATH=!OUT_DIR_FWD!"
set "TC_ARGS_LIB=-DBUILD_SHARED_LIBS=OFF"
set "TC_ARGS_DLL=-DBUILD_SHARED_LIBS=ON"
set "TC_ARCH_FILTER="
call "%~dp0toolchain.bat" :cmake_build
if errorlevel 1 exit /b 1

if exist "!SRC_TESS!\tessdata\eng.traineddata" (
    if not exist "!OUT_DIR!\tessdata\" mkdir "!OUT_DIR!\tessdata"
    copy /y "!SRC_TESS!\tessdata\eng.traineddata" "!OUT_DIR!\tessdata\eng.traineddata" >nul
)
exit /b 0
