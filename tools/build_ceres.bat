@echo off
setlocal EnableExtensions EnableDelayedExpansion

set "AUTO_YES=0"
set "FORCE_REBUILD=0"
set "CUSTOM_DEST="
set "_TC_SKIP=0"
for %%A in (%*) do (
    if "!_TC_SKIP!"=="1" (
        set "_TC_SKIP=0"
    ) else if /i "%%~A"=="--toolchain" (
        set "_TC_SKIP=1"
    ) else if /i "%%~A"=="--force" (
        set "FORCE_REBUILD=1"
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
call "%~dp0toolchain.bat" :init %*
if errorlevel 1 exit /b 1

set "EIGEN_INC="
if defined VC_EIGEN if exist "%VC_EIGEN%\include\Eigen\Dense" set "EIGEN_INC=%VC_EIGEN%\include"
if not defined EIGEN_INC if exist "!DEPS_ROOT!\eigen\include\Eigen\Dense" set "EIGEN_INC=!DEPS_ROOT!\eigen\include"
if not defined EIGEN_INC if exist "!DEPS_ROOT!\eigen\Eigen\Dense" set "EIGEN_INC=!DEPS_ROOT!\eigen"
if not defined EIGEN_INC if exist "!TC_DEPS_BASE!\eigen\include\Eigen\Dense" set "EIGEN_INC=!TC_DEPS_BASE!\eigen\include"
if not defined EIGEN_INC (
    echo [ERROR] Eigen headers not found ^(required by Ceres Solver^). Install Eigen first.
    exit /b 1
)


set "SRC_DIR=!PREBUILDS_ROOT!\ceres"
set "CMAKE_SRC=!SRC_DIR!"
set "BUILD_ROOT=!SRC_DIR!\_build"
set "STAGE_ROOT=!SRC_DIR!\_stage"
set "OUT_DIR=!DEPS_ROOT!\ceres"
set "ROBO_COMMON=/FFT /R:1 /W:1 /NFL /NDL /NJH /NJS /NP"

echo ============================================================================
echo  Build Ceres Solver
echo  Source: !CMAKE_SRC!
echo  Output: !OUT_DIR!
echo ============================================================================

if not exist "!CMAKE_SRC!\CMakeLists.txt" (
    echo [ERROR] CMakeLists.txt not found at "!CMAKE_SRC!". Run download_ceres.bat first.
    exit /b 1
)

call :FindCMake
if not defined CMAKE_EXE (
    echo [ERROR] cmake.exe not found on PATH or inside Visual Studio / Program Files.
    exit /b 1
)
echo [ceres] Using CMake: "!CMAKE_EXE!"

if exist "!OUT_DIR!\" (
    set "DO_OVERWRITE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_OVERWRITE=1"
    ) else (
        set /p "_ANS=[ceres] '!OUT_DIR!' already exists. Rebuild and overwrite? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_OVERWRITE=1"
        if /i "!_ANS!"=="yes" set "DO_OVERWRITE=1"
    )
    if "!DO_OVERWRITE!"=="0" (
        echo [ceres] Build cancelled; existing output preserved.
        exit /b 0
    )
)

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
set "SRC_ABSL=!PREBUILDS_ROOT!\abseil"
if not exist "!SRC_ABSL!\CMakeLists.txt" (
    echo [ceres] abseil-cpp not found at "!SRC_ABSL!"; cloning required dependency...
    git clone --depth 1 "https://github.com/abseil/abseil-cpp.git" "!SRC_ABSL!"
    if errorlevel 1 (
        echo [ERROR] Failed to clone abseil-cpp into "!SRC_ABSL!".
        exit /b 1
    )
)
set "HEADERS_DONE=0"

set "EIGEN3_DIR_ARG="
set "EIGEN3_PREFIX="
if exist "!DEPS_ROOT!\eigen\share\eigen3\cmake\Eigen3Config.cmake" (
    set "EIGEN3_PREFIX=!DEPS_ROOT!\eigen"
    set "EIGEN3_PREFIX=!EIGEN3_PREFIX:\=/!"
    set "EIGEN3_DIR_ARG=-DEigen3_DIR=!EIGEN3_PREFIX!/share/eigen3/cmake"
) else if exist "!DEPS_ROOT!\eigen\lib\cmake\eigen3\Eigen3Config.cmake" (
    set "EIGEN3_PREFIX=!DEPS_ROOT!\eigen"
    set "EIGEN3_PREFIX=!EIGEN3_PREFIX:\=/!"
    set "EIGEN3_DIR_ARG=-DEigen3_DIR=!EIGEN3_PREFIX!/lib/cmake/eigen3"
) else (
    set "SRC_EIGEN=!PREBUILDS_ROOT!\eigen"
    if not exist "!SRC_EIGEN!\CMakeLists.txt" (
        echo [ceres] eigen not found at "!SRC_EIGEN!"; cloning required dependency...
        git clone --depth 1 "https://gitlab.com/libeigen/eigen.git" "!SRC_EIGEN!"
        if errorlevel 1 (
            echo [ERROR] Failed to clone eigen into "!SRC_EIGEN!".
            exit /b 1
        )
    )
    set "BDIR_EIGEN=!BUILD_ROOT!\eigen_cfg"
    set "STAGE_EIGEN=!STAGE_ROOT!\eigen"
    set "STAGE_EIGEN_FWD=!STAGE_EIGEN:\=/!"
    if not exist "!STAGE_EIGEN!\share\eigen3\cmake\Eigen3Config.cmake" (
        echo [ceres/eigen] Installing Eigen3 CMake config...
        if exist "!BDIR_EIGEN!\" rmdir /s /q "!BDIR_EIGEN!"
        "!CMAKE_EXE!" -S "!SRC_EIGEN!" -B "!BDIR_EIGEN!" -DBUILD_TESTING=OFF -DEIGEN_BUILD_DOC=OFF -DEIGEN_BUILD_PKGCONFIG=OFF -DEIGEN_BUILD_BLAS=OFF -DEIGEN_BUILD_LAPACK=OFF -Wno-dev >nul
        if errorlevel 1 (
            echo [ERROR] CMake configure failed for ceres/eigen.
            exit /b 1
        )
        "!CMAKE_EXE!" --install "!BDIR_EIGEN!" --prefix "!STAGE_EIGEN!" >nul
        if errorlevel 1 (
            echo [ERROR] CMake install failed for ceres/eigen.
            exit /b 1
        )
    )
    set "EIGEN3_PREFIX=!STAGE_EIGEN_FWD!"
    set "EIGEN3_DIR_ARG=-DEigen3_DIR=!STAGE_EIGEN_FWD!/share/eigen3/cmake"
)

set "CUR_REV="
for /f "delims=" %%R in ('git -C "!SRC_DIR!" rev-parse HEAD 2^>nul') do set "CUR_REV=%%R"
set "PREV_REV="
if exist "!OUT_DIR!\.wxac_src_rev" (
    set /p PREV_REV=<"!OUT_DIR!\.wxac_src_rev"
)
set "SRC_CHANGED=1"
if defined CUR_REV if "!CUR_REV!"=="!PREV_REV!" set "SRC_CHANGED=0"
if "!FORCE_REBUILD!"=="1" set "SRC_CHANGED=1"

for %%A in (x64 x86) do (
    if /i "%%A"=="x64" ( set "CMAKE_ARCH=x64" ) else ( set "CMAKE_ARCH=Win32" )
    for %%K in (lib dll) do (
        if /i "%%K"=="lib" (
            set "SHARED_FLAG=OFF"
            set "STATIC_FLAG=ON"
        ) else (
            set "SHARED_FLAG=ON"
            set "STATIC_FLAG=OFF"
        )

        set "_NEED_REL=1"
        set "_NEED_DBG=1"
        if "!FORCE_REBUILD!"=="0" (
            if /i "%%K"=="lib" (
                if exist "!OUT_DIR!\%%A\Release\lib\ceres.lib" set "_NEED_REL=0"
                if exist "!OUT_DIR!\%%A\Debug\lib\ceres.lib" set "_NEED_DBG=0"
                if exist "!OUT_DIR!\%%A\Release\lib\absl_based.lib" set "_NEED_REL=1"
                if exist "!OUT_DIR!\%%A\Debug\lib\absl_base.lib" set "_NEED_DBG=1"
            ) else (
                if exist "!OUT_DIR!\%%A\Release\dll\ceres.dll" if exist "!OUT_DIR!\%%A\Release\dll\ceres.lib" set "_NEED_REL=0"
                if exist "!OUT_DIR!\%%A\Debug\dll\ceres.dll" if exist "!OUT_DIR!\%%A\Debug\dll\ceres.lib" set "_NEED_DBG=0"
                if exist "!OUT_DIR!\%%A\Release\dll\abseil_dlld.dll" set "_NEED_REL=1"
                if exist "!OUT_DIR!\%%A\Debug\dll\abseil_dll.dll" set "_NEED_DBG=1"
            )
        )
        set "_SKIP_KIND=0"
        if "!SRC_CHANGED!"=="0" if "!_NEED_REL!"=="0" if "!_NEED_DBG!"=="0" set "_SKIP_KIND=1"
        if "!_NEED_REL!"=="0" if "!_NEED_DBG!"=="0" if not exist "!OUT_DIR!\.wxac_src_rev" set "_SKIP_KIND=1"

        if "!_SKIP_KIND!"=="1" (
            echo [ceres] Skipping %%A / %%K ^(already built^).
        ) else (
            set "ABSL_ARG="
            set "STAGE_ABSL=!STAGE_ROOT!\absl_%%A_%%K"
            if exist "!SRC_ABSL!\CMakeLists.txt" (
                set "BDIR_ABSL=!BUILD_ROOT!\absl_%%A_%%K"
                echo.
                if exist "!BDIR_ABSL!\CMakeCache.txt" (
                    findstr /b /c:"CMAKE_GENERATOR:INTERNAL=Visual Studio" "!BDIR_ABSL!\CMakeCache.txt" >nul 2>&1
                    if errorlevel 1 rmdir /s /q "!BDIR_ABSL!"
                )
                if exist "!BDIR_ABSL!\CMakeCache.txt" (
                    findstr /c:"CMAKE_DEBUG_POSTFIX:STRING=d" "!BDIR_ABSL!\CMakeCache.txt" >nul 2>&1
                    if errorlevel 1 rmdir /s /q "!BDIR_ABSL!"
                )
                if not exist "!BDIR_ABSL!\CMakeCache.txt" (
                    echo [ceres/abseil] Configuring abseil %%A / %%K ^(SHARED=!SHARED_FLAG!^)...
                    "!CMAKE_EXE!" -S "!SRC_ABSL!" -B "!BDIR_ABSL!" -A !CMAKE_ARCH! ^
                        -DCMAKE_CXX_STANDARD=17 ^
                        -DCMAKE_POLICY_DEFAULT_CMP0091=NEW ^
                        -DCMAKE_MSVC_RUNTIME_LIBRARY="MultiThreaded$<$<CONFIG:Debug>:Debug>DLL" ^
                        -DABSL_PROPAGATE_CXX_STD=ON ^
                        -DABSL_BUILD_TESTING=OFF ^
                        -DABSL_USE_GOOGLETEST_HEAD=OFF ^
                        -DBUILD_SHARED_LIBS=!SHARED_FLAG! ^
                        -DCMAKE_WINDOWS_EXPORT_ALL_SYMBOLS=ON ^
                        -DCMAKE_DEBUG_POSTFIX=d ^
                        -Wno-dev
                    if errorlevel 1 (
                        echo [ERROR] CMake configure failed for ceres/abseil %%A / %%K.
                        exit /b 1
                    )
                ) else (
                    echo [ceres/abseil] Reusing existing CMake cache in "!BDIR_ABSL!"...
                )
                if exist "!STAGE_ABSL!\" rmdir /s /q "!STAGE_ABSL!"
                if exist "!STAGE_ABSL!_Release\" rmdir /s /q "!STAGE_ABSL!_Release"
                if exist "!STAGE_ABSL!_Debug\" rmdir /s /q "!STAGE_ABSL!_Debug"
                for %%C in (Release Debug) do (
                    set "_OLD_CL=!_CL_!"
                    if /i "%%C"=="Debug" set "_CL_=/Z7"
                    echo [ceres/abseil] Building abseil %%A / %%C / %%K ...
                    "!CMAKE_EXE!" --build "!BDIR_ABSL!" --config %%C !WXAC_CMAKE_PAR! -- /p:TrackFileAccess=false !WXAC_MSBUILD_PAR!
                    if errorlevel 1 (
                        set "_CL_=!_OLD_CL!"
                        echo [ERROR] CMake build failed for ceres/abseil %%A / %%C / %%K.
                        exit /b 1
                    )
                    set "_CL_=!_OLD_CL!"
                    "!CMAKE_EXE!" --install "!BDIR_ABSL!" --config %%C --prefix "!STAGE_ABSL!" >nul 2>&1
                    "!CMAKE_EXE!" --install "!BDIR_ABSL!" --config %%C --prefix "!STAGE_ABSL!_%%C" >nul 2>&1
                )
                set "STAGE_ABSL_FWD=!STAGE_ABSL:\=/!"
                set "ABSL_ARG=-DCMAKE_PREFIX_PATH=!STAGE_ABSL_FWD!;!EIGEN3_PREFIX! -Dabsl_DIR=!STAGE_ABSL_FWD!/lib/cmake/absl"
            )

            set "BDIR=!BUILD_ROOT!\%%A_%%K"
            echo.
            if exist "!BDIR!\CMakeCache.txt" (
                findstr /b /c:"CMAKE_GENERATOR:INTERNAL=Visual Studio" "!BDIR!\CMakeCache.txt" >nul 2>&1
                if errorlevel 1 (
                    echo [INFO] Removing incompatible CMake cache in "!BDIR!"...
                    rmdir /s /q "!BDIR!"
                )
            )
            if not exist "!BDIR!\CMakeCache.txt" (
                echo [ceres] Configuring %%A / %%K ^(SHARED=!SHARED_FLAG!^)...
                "!CMAKE_EXE!" -S "!CMAKE_SRC!" -B "!BDIR!" -A !CMAKE_ARCH! ^
                    -DCMAKE_POLICY_VERSION_MINIMUM=3.5 ^
                    -DCMAKE_POLICY_DEFAULT_CMP0091=NEW ^
                    -DCMAKE_MSVC_RUNTIME_LIBRARY="MultiThreaded$<$<CONFIG:Debug>:Debug>DLL" ^
                    !ABSL_ARG! !EIGEN3_DIR_ARG! ^
                    -DUSE_CUDA=OFF -DSUITESPARSE=OFF -DEIGENSPARSE=ON -DMINIGLOG=ON -DBUILD_TESTING=OFF -DBUILD_EXAMPLES=OFF -DBUILD_SHARED_LIBS=!SHARED_FLAG! "-DEIGEN_INCLUDE_DIR=!EIGEN_INC!" ^
                    -Wno-dev
                if errorlevel 1 (
                    echo [ERROR] CMake configure failed for ceres %%A / %%K.
                    exit /b 1
                )
            ) else (
                echo [ceres] Reusing existing CMake cache in "!BDIR!"...
            )

            for %%C in (Release Debug) do (
                set "_DO_CFG=1"
                if /i "%%C"=="Release" if "!_NEED_REL!"=="0" set "_DO_CFG=0"
                if /i "%%C"=="Debug" if "!_NEED_DBG!"=="0" set "_DO_CFG=0"
                if "!_DO_CFG!"=="0" (
                    echo [ceres] Keeping existing %%A / %%C / %%K ^(already built^).
                ) else (
                    set "_OLD_CL=!_CL_!"
                    if /i "%%C"=="Debug" set "_CL_=/Z7"

                    echo [ceres] Building %%A / %%C / %%K ...
                    "!CMAKE_EXE!" --build "!BDIR!" --config %%C !WXAC_CMAKE_PAR! -- /p:TrackFileAccess=false !WXAC_MSBUILD_PAR!
                    if errorlevel 1 (
                        set "_CL_=!_OLD_CL!"
                        echo [ERROR] CMake build failed for ceres %%A / %%C / %%K.
                        exit /b 1
                    )
                    set "_CL_=!_OLD_CL!"

                    set "SDIR=!STAGE_ROOT!\%%A_%%C_%%K"
                    if exist "!SDIR!\" rmdir /s /q "!SDIR!"
                    "!CMAKE_EXE!" --install "!BDIR!" --config %%C --prefix "!SDIR!" >nul 2>&1

            set "DEST_BIN=!OUT_DIR!\%%A\%%C\%%K"
            if not exist "!DEST_BIN!\" mkdir "!DEST_BIN!"

            set "PICKED_LIB="
            if exist "!SDIR!\lib\" (
                for /f "delims=" %%F in ('dir /b "!SDIR!\lib\ceres*.lib" 2^>nul') do if not defined PICKED_LIB set "PICKED_LIB=!SDIR!\lib\%%~F"
            )
            if not defined PICKED_LIB if exist "!BDIR!\lib\%%C\" (
                for /f "delims=" %%F in ('dir /b "!BDIR!\lib\%%C\ceres*.lib" 2^>nul') do if not defined PICKED_LIB set "PICKED_LIB=!BDIR!\lib\%%C\%%~F"
            )
            if not defined PICKED_LIB (
                for /f "delims=" %%F in ('dir /s /b "!BDIR!\ceres*.lib" 2^>nul') do (
                    echo "%%~fF" | findstr /i "\\%%C\\" >nul 2>&1
                    if not errorlevel 1 if not defined PICKED_LIB set "PICKED_LIB=%%~fF"
                )
            )
            if not defined PICKED_LIB (
                echo [ERROR] Expected output library for ceres was not produced in %%A / %%C / %%K.
                exit /b 1
            )
            copy /y "!PICKED_LIB!" "!DEST_BIN!\ceres.lib" >nul
            del /q "!DEST_BIN!\absl*.lib" >nul 2>&1
            if exist "!STAGE_ABSL!_%%C\lib\" robocopy "!STAGE_ABSL!_%%C\lib" "!DEST_BIN!" absl*.lib /S %ROBO_COMMON% >nul

            if /i "%%K"=="dll" (
                del /q "!DEST_BIN!\abseil*.dll" >nul 2>&1
                if exist "!SDIR!\bin\" robocopy "!SDIR!\bin" "!DEST_BIN!" *.dll /S %ROBO_COMMON% >nul
                if exist "!SDIR!\lib\" robocopy "!SDIR!\lib" "!DEST_BIN!" *.dll /S %ROBO_COMMON% >nul
                if exist "!BDIR!\bin\%%C\" robocopy "!BDIR!\bin\%%C" "!DEST_BIN!" *.dll /S %ROBO_COMMON% >nul
                if exist "!BDIR!\%%C\" robocopy "!BDIR!\%%C" "!DEST_BIN!" *.dll /S %ROBO_COMMON% >nul
                if exist "!STAGE_ABSL!_%%C\bin\" robocopy "!STAGE_ABSL!_%%C\bin" "!DEST_BIN!" *.dll /S %ROBO_COMMON% >nul
            )

            if "!HEADERS_DONE!"=="0" (
                if not exist "!OUT_DIR!\include\" mkdir "!OUT_DIR!\include"
                if exist "!SDIR!\include\" robocopy "!SDIR!\include" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
                if exist "!SRC_DIR!\include\" robocopy "!SRC_DIR!\include" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
                if exist "!BDIR!\include\" robocopy "!BDIR!\include" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
                if exist "!BDIR!\config\" robocopy "!BDIR!\config" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
                if exist "!SRC_DIR!\internal\ceres\miniglog\" robocopy "!SRC_DIR!\internal\ceres\miniglog" "!OUT_DIR!\include\ceres\internal\miniglog" *.h /S %ROBO_COMMON% >nul
                set "HEADERS_DONE=1"
            )
            if exist "!SDIR!\" rmdir /s /q "!SDIR!"
                )
            )
        if exist "!STAGE_ABSL!\" rmdir /s /q "!STAGE_ABSL!"
        )
    )
)

if not exist "!OUT_DIR!\include\ceres\internal\export.h" (
    if not exist "!OUT_DIR!\include\" mkdir "!OUT_DIR!\include"
    if exist "!SRC_DIR!\include\" robocopy "!SRC_DIR!\include" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
    for %%D in (x64_lib x64_dll x86_lib x86_dll) do (
        if exist "!BUILD_ROOT!\%%D\include\" robocopy "!BUILD_ROOT!\%%D\include" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
        if exist "!BUILD_ROOT!\%%D\config\" robocopy "!BUILD_ROOT!\%%D\config" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
    )
)

if defined CUR_REV (
    if not exist "!OUT_DIR!\" mkdir "!OUT_DIR!"
    > "!OUT_DIR!\.wxac_src_rev" echo !CUR_REV!
)


if exist "!STAGE_ROOT!\" rmdir /s /q "!STAGE_ROOT!"
echo.
echo [ceres] Build completed into "!OUT_DIR!".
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
set "TC_LIB=ceres"
set "TC_SRC=!CMAKE_SRC!"
set "TC_OUT=!OUT_DIR!"
set "TC_ARGS=-DUSE_CUDA=OFF -DSUITESPARSE=OFF -DEIGENSPARSE=ON -DMINIGLOG=ON -DBUILD_TESTING=OFF -DBUILD_EXAMPLES=OFF "-DEIGEN_INCLUDE_DIR=!EIGEN_INC!""
set "TC_ARGS_LIB="
set "TC_ARGS_DLL="
call "%~dp0toolchain.bat" :cmake_build
if errorlevel 1 exit /b 1
exit /b 0
