@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem ============================================================================
rem setup_extra_libs.bat
rem Convenience runner: downloads and builds zlib, FreeType, and all 16 extra
rem libraries in dependency order (zlib first so minizip & libpng succeed).
rem Passes -y for unattended setup if invoked with -y.
rem Passes --toolchain <msvc|ucrt64|mingw32|clang64|clangarm64|llvm-mingw> (or
rem the WXAC_TOOLCHAIN environment variable) through to every download/build
rem script; see docs\COMPILERS.md. --heavy is consumed here and not passed on.
rem ============================================================================

set "PASS_ARGS="
set "INCLUDE_HEAVY=0"
for %%A in (%*) do (
    if /i "%%~A"=="--heavy" (
        set "INCLUDE_HEAVY=1"
    ) else (
        set "PASS_ARGS=!PASS_ARGS! %%A"
    )
)
set "TDIR=%~dp0"
if "%TDIR:~-1%"=="\" set "TDIR=%TDIR:~0,-1%"

for %%L in (bit7z capstone eigen exprtk fmt freetype glm libcurl libjpeg libpng libxls minizip muparser nanomodbus nlohmann_json openxlsx pocketfft kissfft pugixml spdlog spectra stb yyjson zlib zstd taskflow onetbb mimalloc cli11 doctest nanobench hnswlib usearch mlpack duckdb lmdb protobuf flatbuffers tomlplusplus yaml_cpp cpp_httplib nng zeromq ixwebsocket paho_mqtt imgui sdl3 cgal assimp jolt ceres nlopt ffmpeg miniaudio asmjit blend2d skia onnxruntime wasmtime treesitter llama_cpp whisper_cpp yara ) do (
    echo.
    echo #################### [%%L] Downloading ####################
    call "%TDIR%\download_%%L.bat" %PASS_ARGS%
    if errorlevel 1 echo [WARN] download_%%L.bat failed ^(continuing...^).
    echo #################### [%%L] Building ####################
    call "%TDIR%\build_%%L.bat" %PASS_ARGS%
    if errorlevel 1 echo [WARN] build_%%L.bat failed ^(continuing...^).
)

if "%INCLUDE_HEAVY%"=="1" (
    for %%L in (abseil opencv tesseract rocksdb grpc opencascade hdf5 llvm ) do (
        echo.
        echo #################### [HEAVY: %%L] Downloading ####################
        call "%TDIR%\download_%%L.bat" %PASS_ARGS%
        echo #################### [HEAVY: %%L] Building ####################
        call "%TDIR%\build_%%L.bat" %PASS_ARGS%
    )
)

echo.
echo ============================================================================
echo Finished setup_extra_libs.bat ^(pass --heavy to also build abseil/opencv/grpc/occt/hdf5/rocksdb/llvm^)
echo ============================================================================
exit /b 0
