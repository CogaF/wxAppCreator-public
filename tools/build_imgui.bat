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
call "%~dp0toolchain.bat" :init %*
if errorlevel 1 exit /b 1

set "SRC_DIR=!PREBUILDS_ROOT!\imgui"
set "CMAKE_SRC=!SRC_DIR!\_cmake_wrap"
set "BUILD_ROOT=!SRC_DIR!\_build"
set "STAGE_ROOT=!SRC_DIR!\_stage"
set "OUT_DIR=!DEPS_ROOT!\imgui"
set "ROBO_COMMON=/FFT /R:1 /W:1 /NFL /NDL /NJH /NJS /NP"

echo ============================================================================
echo  Build Dear ImGui
echo  Source: !CMAKE_SRC!
echo  Output: !OUT_DIR!
echo ============================================================================

set "WRAP_DIR=!SRC_DIR!\_cmake_wrap"
if not exist "!WRAP_DIR!\" mkdir "!WRAP_DIR!"
echo cmake_minimum_required(VERSION 3.16) > "!WRAP_DIR!\CMakeLists.txt"
echo project(imgui LANGUAGES CXX) >> "!WRAP_DIR!\CMakeLists.txt"
echo option(BUILD_SHARED_LIBS "Shared" OFF) >> "!WRAP_DIR!\CMakeLists.txt"
echo set(SRC_ROOT "${CMAKE_CURRENT_LIST_DIR}/..") >> "!WRAP_DIR!\CMakeLists.txt"
echo file(GLOB IMGUI_SRCS "${SRC_ROOT}/*.cpp") >> "!WRAP_DIR!\CMakeLists.txt"
echo list(APPEND IMGUI_SRCS >> "!WRAP_DIR!\CMakeLists.txt"
echo   "${SRC_ROOT}/backends/imgui_impl_win32.cpp" >> "!WRAP_DIR!\CMakeLists.txt"
echo   "${SRC_ROOT}/backends/imgui_impl_opengl3.cpp" >> "!WRAP_DIR!\CMakeLists.txt"
echo   "${SRC_ROOT}/backends/imgui_impl_dx11.cpp" >> "!WRAP_DIR!\CMakeLists.txt"
echo ) >> "!WRAP_DIR!\CMakeLists.txt"
echo add_library(imgui ${IMGUI_SRCS}) >> "!WRAP_DIR!\CMakeLists.txt"
echo set_target_properties(imgui PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON) >> "!WRAP_DIR!\CMakeLists.txt"
echo target_include_directories(imgui PUBLIC "${SRC_ROOT}" "${SRC_ROOT}/backends") >> "!WRAP_DIR!\CMakeLists.txt"
echo install(TARGETS imgui ARCHIVE DESTINATION lib LIBRARY DESTINATION lib RUNTIME DESTINATION bin) >> "!WRAP_DIR!\CMakeLists.txt"
echo install(FILES "${SRC_ROOT}/imgui.h" "${SRC_ROOT}/imconfig.h" "${SRC_ROOT}/imgui_internal.h" >> "!WRAP_DIR!\CMakeLists.txt"
echo   "${SRC_ROOT}/imstb_rectpack.h" "${SRC_ROOT}/imstb_textedit.h" "${SRC_ROOT}/imstb_truetype.h" >> "!WRAP_DIR!\CMakeLists.txt"
echo   "${SRC_ROOT}/backends/imgui_impl_win32.h" "${SRC_ROOT}/backends/imgui_impl_opengl3.h" "${SRC_ROOT}/backends/imgui_impl_dx11.h" >> "!WRAP_DIR!\CMakeLists.txt"
echo   DESTINATION include) >> "!WRAP_DIR!\CMakeLists.txt"
if not exist "!CMAKE_SRC!\CMakeLists.txt" (
    echo [ERROR] CMakeLists.txt not found at "!CMAKE_SRC!". Run download_imgui.bat first.
    exit /b 1
)

call :FindCMake
if not defined CMAKE_EXE (
    echo [ERROR] cmake.exe not found on PATH or inside Visual Studio / Program Files.
    exit /b 1
)
echo [imgui] Using CMake: "!CMAKE_EXE!"

if exist "!OUT_DIR!\" (
    set "DO_OVERWRITE=0"
    if "!AUTO_YES!"=="1" (
        set "DO_OVERWRITE=1"
    ) else (
        set /p "_ANS=[imgui] '!OUT_DIR!' already exists. Rebuild and overwrite? [y/N]: "
        if /i "!_ANS!"=="y" set "DO_OVERWRITE=1"
        if /i "!_ANS!"=="yes" set "DO_OVERWRITE=1"
    )
    if "!DO_OVERWRITE!"=="0" (
        echo [imgui] Build cancelled; existing output preserved.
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

set "HEADERS_DONE=0"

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
        set "BDIR=!BUILD_ROOT!\%%A_%%K"
        echo.
        echo [imgui] Configuring %%A / %%K ^(SHARED=!SHARED_FLAG!^)...
        if exist "!BDIR!\CMakeCache.txt" (
            findstr /b /c:"CMAKE_GENERATOR:INTERNAL=Visual Studio" "!BDIR!\CMakeCache.txt" >nul 2>&1
            if errorlevel 1 (
                echo [INFO] Removing incompatible CMake cache in "!BDIR!"...
                rmdir /s /q "!BDIR!"
            )
        )
        "!CMAKE_EXE!" -S "!CMAKE_SRC!" -B "!BDIR!" -A !CMAKE_ARCH! ^
            -DCMAKE_POLICY_VERSION_MINIMUM=3.5 ^
            -DBUILD_SHARED_LIBS=!SHARED_FLAG! ^
            -Wno-dev
        if errorlevel 1 (
            echo [ERROR] CMake configure failed for imgui %%A / %%K.
            exit /b 1
        )

        for %%C in (Release Debug) do (
            echo [imgui] Building %%A / %%C / %%K ...
            "!CMAKE_EXE!" --build "!BDIR!" --config %%C !WXAC_CMAKE_PAR!
            if errorlevel 1 (
                echo [ERROR] CMake build failed for imgui %%A / %%C / %%K.
                exit /b 1
            )

            set "SDIR=!STAGE_ROOT!\%%A_%%C_%%K"
            if exist "!SDIR!\" rmdir /s /q "!SDIR!"
            "!CMAKE_EXE!" --install "!BDIR!" --config %%C --prefix "!SDIR!" >nul 2>&1

            set "DEST_BIN=!OUT_DIR!\%%A\%%C\%%K"
            if not exist "!DEST_BIN!\" mkdir "!DEST_BIN!"

            set "PICKED_LIB="
            for %%F in ("!SDIR!\lib\*.lib") do if not defined PICKED_LIB set "PICKED_LIB=%%~F"
            if not defined PICKED_LIB for %%F in ("!BDIR!\%%C\*.lib") do if not defined PICKED_LIB set "PICKED_LIB=%%~F"
            if not defined PICKED_LIB for /r "!BDIR!\%%C" %%F in (*.lib) do if not defined PICKED_LIB set "PICKED_LIB=%%~F"
            if not defined PICKED_LIB (
                echo [ERROR] Expected output library for imgui was not produced in %%A / %%C / %%K.
                exit /b 1
            )
            copy /y "!PICKED_LIB!" "!DEST_BIN!\imgui.lib" >nul

            if /i "%%K"=="dll" (
                if exist "!SDIR!\bin\" robocopy "!SDIR!\bin" "!DEST_BIN!" *.dll /S %ROBO_COMMON% >nul
                if exist "!SDIR!\lib\" robocopy "!SDIR!\lib" "!DEST_BIN!" *.dll /S %ROBO_COMMON% >nul
                if exist "!BDIR!\%%C\" robocopy "!BDIR!\%%C" "!DEST_BIN!" *.dll /S %ROBO_COMMON% >nul
            )

            if "!HEADERS_DONE!"=="0" (
                if exist "!SDIR!\include\" (
                    if not exist "!OUT_DIR!\include\" mkdir "!OUT_DIR!\include"
                    robocopy "!SDIR!\include" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
                    set "HEADERS_DONE=1"
                ) else if exist "!SRC_DIR!\include\" (
                    if not exist "!OUT_DIR!\include\" mkdir "!OUT_DIR!\include"
                    robocopy "!SRC_DIR!\include" "!OUT_DIR!\include" /S %ROBO_COMMON% >nul
                    set "HEADERS_DONE=1"
                )
            )
            if exist "!SDIR!\" rmdir /s /q "!SDIR!"
        )
    )
)


if exist "!STAGE_ROOT!\" rmdir /s /q "!STAGE_ROOT!"
echo.
echo [imgui] Build completed into "!OUT_DIR!".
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
set "TC_LIB=imgui"
set "TC_SRC=!CMAKE_SRC!"
set "TC_OUT=!OUT_DIR!"
set "TC_ARGS="
set "TC_ARGS_LIB="
set "TC_ARGS_DLL=-DCMAKE_CXX_STANDARD_LIBRARIES="-ld3d11 -ld3dcompiler -ldxgi -lopengl32 -ldwmapi -lgdi32 -limm32""
call "%~dp0toolchain.bat" :cmake_build
if errorlevel 1 exit /b 1
exit /b 0
