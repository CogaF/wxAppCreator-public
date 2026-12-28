@echo off
setlocal EnableExtensions EnableDelayedExpansion

REM ============================================================================
REM wxAppCreator - Minimal Dependencies Bundler (lib_dependencies)
REM ----------------------------------------------------------------------------
REM Copies STRICTLY necessary headers, .lib, and .dll files (no .pdb/.obj/.ilk/
REM .exp/.tlog/docs/samples/sources/empty dirs) into a single self-contained
REM folder so you can zip/7z it as "lib_dependencies" and ship it with the exe.
REM
REM Usage:
REM   1) Put a copy of this .bat inside an empty folder (e.g. C:\lib_dependencies)
REM      and double-click it  -> bundles directly into that same folder.
REM   2) Or pass target folder / flags:
REM      bundle_lib_dependencies.bat "D:\path\to\lib_dependencies" [-y]
REM   3) --toolchain <ucrt64|mingw32|clang64|clangarm64|llvm-mingw> (or the
REM      WXAC_TOOLCHAIN environment variable) bundles the per-toolchain root
REM      "<folder>_<toolchain>" built by build_*.bat --toolchain ...; the MSVC
REM      sources (VC_* variables, C:\CppLibs) are not used then.
REM      See docs\COMPILERS.md.
REM ============================================================================

set "AUTO_YES=0"
set "MAKE_7Z=0"
set "DEST="
set "BUNDLE_TC="
set "_TC_SKIP=0"
for %%A in (%*) do (
    if "!_TC_SKIP!"=="1" (
        set "BUNDLE_TC=%%~A"
        set "_TC_SKIP=0"
    ) else if /i "%%~A"=="--toolchain" (
        set "_TC_SKIP=1"
    ) else if /i "%%~A"=="--7z" (
        set "MAKE_7Z=1"
    ) else if /i "%%~A"=="-y" (
        set "AUTO_YES=1"
    ) else if /i "%%~A"=="/y" (
        set "AUTO_YES=1"
    ) else if not defined DEST (
        set "DEST=%%~fA"
    )
)
if not defined DEST (
    if exist "%~dp0..\skeleton\" if exist "%~dp0..\libraries\" (
        for %%I in ("%~dp0..") do set "DEST=%%~fI\lib_dependencies"
    )
)
if not defined DEST set "DEST=%~dp0"
if "!DEST:~-1!"=="\" set "DEST=!DEST:~0,-1!"

if not defined BUNDLE_TC if defined WXAC_TOOLCHAIN set "BUNDLE_TC=!WXAC_TOOLCHAIN!"
if not defined BUNDLE_TC set "BUNDLE_TC=msvc"
set "_TC_OK=0"
for %%T in (msvc ucrt64 mingw32 clang64 clangarm64 llvm-mingw) do if /i "!BUNDLE_TC!"=="%%T" (
    set "BUNDLE_TC=%%T"
    set "_TC_OK=1"
)
if "!_TC_OK!"=="0" (
    echo [ERROR] Unknown toolchain "!BUNDLE_TC!". Use msvc, ucrt64, mingw32, clang64, clangarm64 or llvm-mingw.
    exit /b 1
)
if not "!BUNDLE_TC!"=="msvc" call :TcDestSuffix

if not exist "!DEST!" mkdir "!DEST!"
echo ============================================================================
echo  Bundling strictly necessary library files into:
echo    "!DEST!"
echo ============================================================================
echo.

set /a FOUND_COUNT=0
set /a SKIP_COUNT=0
set /a MISS_COUNT=0
set "UPDATE_ALL=0"
set "SKIP_ALL=0"
if "!AUTO_YES!"=="1" set "UPDATE_ALL=1"
set "ROBO_COMMON=/FFT /R:1 /W:1 /NFL /NDL /NJH /NJS /NP"

if not "!BUNDLE_TC!"=="msvc" goto :BundleToolchain

call :Bundle_wxWidgets
call :Bundle_Boost
call :Bundle_SQLite3
call :Bundle_SQLite3MC
call :Bundle_Serial
call :Bundle_Lua
call :Bundle_Libsodium
call :Bundle_OpenSSL
call :Bundle_PoDoFo
call :Bundle_Libusb
call :Bundle_WxGraph
call :Bundle_OpenXLSX
call :Bundle_Libxls
call :Bundle_MuParser
call :Bundle_ExprTk
call :Bundle_Eigen
call :Bundle_Optional "VC_ZLIB" "zlib" "zlib"
call :Bundle_Optional "VC_FREETYPE" "freetype" "freetype"
call :Bundle_Optional "VC_ZSTD" "zstd" "zstd"
call :Bundle_Optional "VC_MINIZIP" "minizip" "minizip"
call :Bundle_Optional "VC_LIBPNG" "libpng" "libpng"
call :Bundle_Optional "VC_LIBJPEG" "libjpeg" "libjpeg"
call :Bundle_Optional "VC_STB" "stb" "stb"
call :Bundle_Optional "VC_NLOHMANN_JSON" "nlohmann_json" "nlohmann_json"
call :Bundle_Optional "VC_YYJSON" "yyjson" "yyjson"
call :Bundle_Optional "VC_PUGIXML" "pugixml" "pugixml"
call :Bundle_Optional "VC_CAPSTONE" "capstone" "capstone"
call :Bundle_Optional "VC_POCKETFFT" "pocketfft" "pocketfft"
call :Bundle_Optional "VC_KISSFFT" "kissfft" "kissfft"
call :Bundle_Optional "VC_SPECTRA" "spectra" "spectra"
call :Bundle_Optional "VC_GLM" "glm" "glm"
call :Bundle_Optional "VC_NANOMODBUS" "nanomodbus" "nanomodbus"
call :Bundle_Optional "VC_CURL" "libcurl" "libcurl"
call :Bundle_Optional "VC_FMT" "fmt" "fmt"
call :Bundle_Optional "VC_SPDLOG" "spdlog" "spdlog"
call :Bundle_Optional "VC_BIT7Z" "bit7z" "bit7z"
call :Bundle_Optional "VC_TASKFLOW" "taskflow" "taskflow"
call :Bundle_Optional "VC_TBB" "onetbb" "onetbb"
call :Bundle_Optional "VC_ABSEIL" "abseil" "abseil"
call :Bundle_Optional "VC_MIMALLOC" "mimalloc" "mimalloc"
call :Bundle_Optional "VC_CLI11" "cli11" "cli11"
call :Bundle_Optional "VC_DOCTEST" "doctest" "doctest"
call :Bundle_Optional "VC_NANOBENCH" "nanobench" "nanobench"
call :Bundle_Optional "VC_LLAMA_CPP" "llama_cpp" "llama_cpp"
call :Bundle_Optional "VC_WHISPER_CPP" "whisper_cpp" "whisper_cpp"
call :Bundle_Optional "VC_ONNXRUNTIME" "onnxruntime" "onnxruntime"
call :Bundle_Optional "VC_OPENCV" "opencv" "opencv"
call :Bundle_Optional "VC_TESSERACT" "tesseract" "tesseract"
call :Bundle_Optional "VC_HNSWLIB" "hnswlib" "hnswlib"
call :Bundle_Optional "VC_USEARCH" "usearch" "usearch"
call :Bundle_Optional "VC_MLPACK" "mlpack" "mlpack"
call :Bundle_Optional "VC_DUCKDB" "duckdb" "duckdb"
call :Bundle_Optional "VC_LMDB" "lmdb" "lmdb"
call :Bundle_Optional "VC_ROCKSDB" "rocksdb" "rocksdb"
call :Bundle_Optional "VC_PROTOBUF" "protobuf" "protobuf"
call :Bundle_Optional "VC_FLATBUFFERS" "flatbuffers" "flatbuffers"
call :Bundle_Optional "VC_TOMLPP" "tomlplusplus" "tomlplusplus"
call :Bundle_Optional "VC_YAML_CPP" "yaml_cpp" "yaml_cpp"
call :Bundle_Optional "VC_CPP_HTTPLIB" "cpp_httplib" "cpp_httplib"
call :Bundle_Optional "VC_GRPC" "grpc" "grpc"
call :Bundle_Optional "VC_NNG" "nng" "nng"
call :Bundle_Optional "VC_ZEROMQ" "zeromq" "zeromq"
call :Bundle_Optional "VC_IXWEBSOCKET" "ixwebsocket" "ixwebsocket"
call :Bundle_Optional "VC_PAHO_MQTT" "paho_mqtt" "paho_mqtt"
call :Bundle_Optional "VC_IMGUI" "imgui" "imgui"
call :Bundle_Optional "VC_SDL3" "sdl3" "sdl3"
call :Bundle_Optional "VC_OPENCASCADE" "opencascade" "opencascade"
call :Bundle_Optional "VC_CGAL" "cgal" "cgal"
call :Bundle_Optional "VC_ASSIMP" "assimp" "assimp"
call :Bundle_Optional "VC_JOLT" "jolt" "jolt"
call :Bundle_Optional "VC_CERES" "ceres" "ceres"
call :Bundle_Optional "VC_NLOPT" "nlopt" "nlopt"
call :Bundle_Optional "VC_HDF5" "hdf5" "hdf5"
call :Bundle_Optional "VC_FFMPEG" "ffmpeg" "ffmpeg"
call :Bundle_Optional "VC_MINIAUDIO" "miniaudio" "miniaudio"
call :Bundle_Optional "VC_BLEND2D" "blend2d" "blend2d"
call :Bundle_Optional "VC_SKIA" "skia" "skia"
call :Bundle_Optional "VC_WASMTIME" "wasmtime" "wasmtime"
call :Bundle_Optional "VC_TREESITTER" "treesitter" "treesitter"
call :Bundle_Optional "VC_ASMJIT" "asmjit" "asmjit"
call :Bundle_Optional "VC_YARA" "yara" "yara"
call :Bundle_Optional "VC_LLVM" "llvm" "llvm"
call :Bundle_Optional "VC_GLEW" "glew" "glew"
call :Bundle_Optional "VC_FREEGLUT" "freeglut" "freeglut"
call :Bundle_Optional "VC_GLFW" "glfw" "glfw"
goto :BundleSummary

:BundleToolchain
echo [INFO] Toolchain !BUNDLE_TC!: only libraries built in place by
echo        build_*.bat --toolchain !BUNDLE_TC! are reported; wxWidgets, Boost,
echo        SQLite3, OpenSSL, PoDoFo and the other core MSVC builds ^(WXWIN /
echo        VC_* variables^) are not bundled for this toolchain.
for %%L in (openxlsx libxls muparser exprtk eigen zlib freetype zstd minizip libpng libjpeg stb nlohmann_json yyjson pugixml capstone pocketfft kissfft spectra glm nanomodbus libcurl fmt spdlog bit7z taskflow onetbb abseil mimalloc cli11 doctest nanobench llama_cpp whisper_cpp tesseract hnswlib usearch mlpack lmdb rocksdb protobuf flatbuffers tomlplusplus yaml_cpp cpp_httplib grpc nng zeromq ixwebsocket imgui sdl3 opencascade cgal assimp jolt ceres nlopt hdf5 miniaudio blend2d treesitter asmjit llvm glew freeglut glfw) do (
    if exist "!DEST!\%%L\include\" (
        echo [%%L] In place at "!DEST!\%%L".
        set /a FOUND_COUNT+=1
    )
)

:BundleSummary
echo.
if not defined PREBUILDS_ROOT set "PREBUILDS_ROOT=C:\CppLibs_preBuild"
if not defined LIBS_ROOT set "LIBS_ROOT=C:\CppLibs"
where powershell >nul 2>&1
if not errorlevel 1 (
    if exist "%~dp0generate_bundle_docs.ps1" (
        powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0generate_bundle_docs.ps1" -DestDir "!DEST!" -LibrariesDir "%~dp0..\libraries" -PrebuildsRoot "!PREBUILDS_ROOT!" -LibsRoot "!LIBS_ROOT!" -Toolchain "!BUNDLE_TC!"
    )
)
echo ============================================================================
echo  Done. Bundled !FOUND_COUNT! libraries (!SKIP_COUNT! kept existing, !MISS_COUNT! missing).
where powershell >nul 2>&1
if not errorlevel 1 (
    powershell -NoProfile -Command "$f=(Get-ChildItem -LiteralPath '!DEST!' -Recurse -File); $mb=[math]::Round((($f|Measure-Object Length -Sum).Sum)/1MB,1); Write-Host ('  Total size: {0} files, {1} MB' -f $f.Count,$mb)"
)

set "SEVENZ_EXE="
where 7z >nul 2>&1 && for /f "delims=" %%Z in ('where 7z 2^>nul') do if not defined SEVENZ_EXE set "SEVENZ_EXE=%%~fZ"
if not defined SEVENZ_EXE if exist "%ProgramFiles%\7-Zip\7z.exe" set "SEVENZ_EXE=%ProgramFiles%\7-Zip\7z.exe"
if not defined SEVENZ_EXE if exist "%ProgramFiles(x86)%\7-Zip\7z.exe" set "SEVENZ_EXE=%ProgramFiles(x86)%\7-Zip\7z.exe"

if "!MAKE_7Z!"=="1" (
    if defined SEVENZ_EXE (
        set "OUT_7Z=!DEST!.7z"
        if exist "%~dp0..\installer\" (
            if not exist "%~dp0..\installer\Output\" mkdir "%~dp0..\installer\Output"
            for %%O in ("%~dp0..\installer\Output") do set "OUT_7Z=%%~fO\wxAppCreator-libs.7z"
        )
        echo [7z] Packing "!OUT_7Z!" using "!SEVENZ_EXE!"...
        if exist "!OUT_7Z!" del /f /q "!OUT_7Z!"
        "!SEVENZ_EXE!" a -t7z -mx=5 -mmt=on "!OUT_7Z!" "!DEST!\*"
        if not errorlevel 1 (
            echo [7z] Created "!OUT_7Z!" ^(with LICENSE.md, THIRD-PARTY-NOTICES.md, BUILD_INSTRUCTIONS.md, LICENSES\^).
        ) else (
            echo [ERROR] 7z compression failed.
        )
    ) else (
        echo [WARN] --7z requested but 7z.exe was not found on PATH or in Program Files\7-Zip.
    )
) else (
    echo  Included docs: LICENSE.md, THIRD-PARTY-NOTICES.md, BUILD_INSTRUCTIONS.md, LICENSES\
    echo  Next step:
    echo    - Run again with --7z to pack "!DEST!.7z", OR compress "!DEST!" manually,
    echo      OR point wxAppCreator ^> Dependencies ^> "Browse & Scan..." to "!DEST!".
)
echo ============================================================================
if "!AUTO_YES!"=="0" pause
exit /b 0

REM ============================================================================
REM Per-Library Bundlers
REM ============================================================================

:Bundle_wxWidgets
call :ResolveSource WXWIN "wxWidgets-3.3.3" "wxWidgets"
if not defined SRC (
    echo [wxwidgets] SKIPPED - set WXWIN or place at C:\CppLibs\wxWidgets-3.3.3
    set /a MISS_COUNT+=1
    exit /b 0
)
set "DST=!DEST!\wxWidgets-3.3.3"
call :ConfirmUpdate "wxwidgets" "!SRC!" "!DST!"
if not "!DO_UPDATE!"=="1" exit /b 0
echo [wxwidgets] "!SRC!" -^> "!DST!"
if exist "!SRC!\include\" robocopy "!SRC!\include" "!DST!\include" /S %ROBO_COMMON% /XD .git doxygen >nul
for /d %%D in ("!SRC!\lib\vc*") do (
    robocopy "%%~fD" "!DST!\lib\%%~nxD" *.lib *.dll *.h /S %ROBO_COMMON% /XF *.pdb *.ilk *.exp *.obj *.idb *.tlog *.ipdb *.iobj >nul
)
set /a FOUND_COUNT+=1
exit /b 0

:Bundle_Boost
call :ResolveSource VC_BOOST "boost" "boost_1_86_0" "boost_1_87_0" "boost_1_85_0"
if not defined SRC (
    echo [boost] SKIPPED - set VC_BOOST or place at C:\CppLibs\boost
    set /a MISS_COUNT+=1
    exit /b 0
)
set "DST=!DEST!\boost"
call :ConfirmUpdate "boost" "!SRC!" "!DST!"
if not "!DO_UPDATE!"=="1" exit /b 0
echo [boost] "!SRC!" -^> "!DST!"
if exist "!SRC!\boost\" (
    robocopy "!SRC!\boost" "!DST!\boost" /S %ROBO_COMMON% /XD .git test doc example >nul
) else if exist "!SRC!\include\boost\" (
    robocopy "!SRC!\include\boost" "!DST!\include\boost" /S %ROBO_COMMON% /XD .git test doc example >nul
) else (
    for /d %%D in ("!SRC!\boost*") do (
        if exist "%%~fD\boost\" robocopy "%%~fD\boost" "!DST!\boost" /S %ROBO_COMMON% /XD .git test doc example >nul
    )
)
set /a FOUND_COUNT+=1
exit /b 0

:Bundle_SQLite3
call :ResolveSource VC_SQLITE "SQLite3" "sqlite3"
if not defined SRC (
    echo [sqlite3] SKIPPED ^(optional^) - VC_SQLITE not found
    exit /b 0
)
set "DST=!DEST!\SQLite3"
call :ConfirmUpdate "sqlite3" "!SRC!" "!DST!"
if not "!DO_UPDATE!"=="1" exit /b 0
echo [sqlite3] "!SRC!" -^> "!DST!"
call :CopyIncAndArch "!SRC!" "!DST!"
set /a FOUND_COUNT+=1
exit /b 0

:Bundle_SQLite3MC
call :ResolveSource VC_SQLITE_3MC "SQLite3MC" "sqlite3mc"
if not defined SRC (
    echo [sqlite3mc] SKIPPED - set VC_SQLITE_3MC or place at C:\CppLibs\SQLite3MC
    set /a MISS_COUNT+=1
    exit /b 0
)
set "DST=!DEST!\SQLite3MC"
call :ConfirmUpdate "sqlite3mc" "!SRC!" "!DST!"
if not "!DO_UPDATE!"=="1" exit /b 0
echo [sqlite3mc] "!SRC!" -^> "!DST!"
call :CopyIncAndArch "!SRC!" "!DST!"
set /a FOUND_COUNT+=1
exit /b 0

:Bundle_Serial
call :ResolveSource VC_WJWWOOD_SERIAL "wjwwood_serial" "serial"
if not defined SRC (
    echo [serial] SKIPPED - set VC_WJWWOOD_SERIAL or place at C:\CppLibs\wjwwood_serial
    set /a MISS_COUNT+=1
    exit /b 0
)
set "DST=!DEST!\serial"
call :ConfirmUpdate "serial" "!SRC!" "!DST!"
if not "!DO_UPDATE!"=="1" exit /b 0
echo [serial] "!SRC!" -^> "!DST!"
call :CopyIncAndArch "!SRC!" "!DST!"
set /a FOUND_COUNT+=1
exit /b 0

:Bundle_Lua
call :ResolveSource VC_LUA "libLua\Lua_builder" "lua-5.4" "lua"
if not defined SRC (
    echo [lua] SKIPPED - set VC_LUA or place at C:\CppLibs\libLua\Lua_builder
    set /a MISS_COUNT+=1
    exit /b 0
)
set "DST=!DEST!\lua-5.4"
call :ConfirmUpdate "lua" "!SRC!" "!DST!"
if not "!DO_UPDATE!"=="1" exit /b 0
echo [lua] "!SRC!" -^> "!DST!"
if exist "!SRC!\Builds\include\" (
    call :CopyIncAndArch "!SRC!\Builds" "!DST!"
) else (
    call :CopyIncAndArch "!SRC!" "!DST!"
)
set /a FOUND_COUNT+=1
exit /b 0

:Bundle_Libsodium
call :ResolveSource VC_SODIUM "libsodium" "sodium"
if not defined SRC (
    echo [libsodium] SKIPPED - set VC_SODIUM or place at C:\CppLibs\libsodium
    set /a MISS_COUNT+=1
    exit /b 0
)
set "DST=!DEST!\libsodium"
call :ConfirmUpdate "libsodium" "!SRC!" "!DST!"
if not "!DO_UPDATE!"=="1" exit /b 0
echo [libsodium] "!SRC!" -^> "!DST!"
call :CopyIncAndArch "!SRC!" "!DST!"
set /a FOUND_COUNT+=1
exit /b 0

:Bundle_OpenSSL
call :ResolveSource VC_OPENSSL "openssl" "OpenSSL"
if not defined SRC (
    echo [openssl] SKIPPED - set VC_OPENSSL or place at C:\CppLibs\openssl
    set /a MISS_COUNT+=1
    exit /b 0
)
set "DST=!DEST!\OpenSSL"
call :ConfirmUpdate "openssl" "!SRC!" "!DST!"
if not "!DO_UPDATE!"=="1" exit /b 0
echo [openssl] "!SRC!" -^> "!DST!"
if exist "!SRC!\include\" robocopy "!SRC!\include" "!DST!\include" /S %ROBO_COMMON% /XF *.pdb >nul
if exist "!SRC!\lib\" robocopy "!SRC!\lib" "!DST!\lib" *.lib /S %ROBO_COMMON% >nul
if exist "!SRC!\bin\" robocopy "!SRC!\bin" "!DST!\bin" *.dll %ROBO_COMMON% >nul
if exist "!SRC!\x64\include\" robocopy "!SRC!\x64\include" "!DST!\x64\include" /S %ROBO_COMMON% /XF *.pdb >nul
if exist "!SRC!\x86\include\" robocopy "!SRC!\x86\include" "!DST!\x86\include" /S %ROBO_COMMON% /XF *.pdb >nul
if exist "!SRC!\x64\" robocopy "!SRC!\x64" "!DST!\x64" *.lib *.dll *.cmake /S %ROBO_COMMON% >nul
if exist "!SRC!\x86\" robocopy "!SRC!\x86" "!DST!\x86" *.lib *.dll *.cmake /S %ROBO_COMMON% >nul
set /a FOUND_COUNT+=1
exit /b 0

:Bundle_PoDoFo
call :ResolveSource VC_PODOFO "podofo" "PoDoFo"
if not defined SRC (
    echo [podofo] SKIPPED - set VC_PODOFO or place at C:\CppLibs\podofo
    set /a MISS_COUNT+=1
    exit /b 0
)
set "DST=!DEST!\podofo"
call :ConfirmUpdate "podofo" "!SRC!" "!DST!"
if not "!DO_UPDATE!"=="1" exit /b 0
echo [podofo] "!SRC!" -^> "!DST!"
for %%K in (shared static) do (
    if exist "!SRC!\%%K\" (
        for %%A in (x64 x86) do (
            for %%C in (Debug Release) do (
                if exist "!SRC!\%%K\%%A\%%C\include\" robocopy "!SRC!\%%K\%%A\%%C\include" "!DST!\%%K\%%A\%%C\include" /S %ROBO_COMMON% >nul
                if exist "!SRC!\%%K\%%A\%%C\lib\" robocopy "!SRC!\%%K\%%A\%%C\lib" "!DST!\%%K\%%A\%%C\lib" *.lib /S %ROBO_COMMON% >nul
                if exist "!SRC!\%%K\%%A\%%C\bin\" robocopy "!SRC!\%%K\%%A\%%C\bin" "!DST!\%%K\%%A\%%C\bin" *.dll /S %ROBO_COMMON% >nul
            )
        )
    )
)
if exist "!SRC!\include\" robocopy "!SRC!\include" "!DST!\include" /S %ROBO_COMMON% >nul
if exist "!SRC!\lib\" robocopy "!SRC!\lib" "!DST!\lib" *.lib /S %ROBO_COMMON% >nul
if exist "!SRC!\bin\" robocopy "!SRC!\bin" "!DST!\bin" *.dll /S %ROBO_COMMON% >nul
set /a FOUND_COUNT+=1
exit /b 0

:Bundle_Libusb
call :ResolveSource VC_LIBUSB "libusb"
if not defined SRC (
    echo [libusb] SKIPPED - set VC_LIBUSB or place at C:\CppLibs\libusb
    set /a MISS_COUNT+=1
    exit /b 0
)
set "DST=!DEST!\libusb"
call :ConfirmUpdate "libusb" "!SRC!" "!DST!"
if not "!DO_UPDATE!"=="1" exit /b 0
echo [libusb] "!SRC!" -^> "!DST!"
if exist "!SRC!\include\" robocopy "!SRC!\include" "!DST!\include" /S %ROBO_COMMON% >nul
for %%V in (VS2025 VS2022 VS2019) do (
    if exist "!SRC!\%%V\" (
        for %%A in (MS64 MS32) do (
            if exist "!SRC!\%%V\%%A\dll\" robocopy "!SRC!\%%V\%%A\dll" "!DST!\%%V\%%A\dll" *.lib *.dll %ROBO_COMMON% >nul
            if exist "!SRC!\%%V\%%A\static\" robocopy "!SRC!\%%V\%%A\static" "!DST!\%%V\%%A\static" *.lib %ROBO_COMMON% >nul
        )
    )
)
if exist "!SRC!\bin\" robocopy "!SRC!\bin" "!DST!\bin" *.dll /S %ROBO_COMMON% >nul
set /a FOUND_COUNT+=1
exit /b 0

:Bundle_WxGraph
call :ResolveSource VC_WXGRAPH "wxGraph"
if not defined SRC (
    echo [wxgraph] SKIPPED - set VC_WXGRAPH or place at C:\CppLibs\wxGraph
    set /a MISS_COUNT+=1
    exit /b 0
)
set "DST=!DEST!\wxGraph"
call :ConfirmUpdate "wxgraph" "!SRC!" "!DST!"
if not "!DO_UPDATE!"=="1" exit /b 0
echo [wxgraph] "!SRC!" -^> "!DST!"
if exist "!SRC!\include\" robocopy "!SRC!\include" "!DST!\include" /S %ROBO_COMMON% >nul
if exist "!SRC!\build\include\" robocopy "!SRC!\build\include" "!DST!\include" /S %ROBO_COMMON% >nul
for %%C in (Debug Release) do (
    if exist "!SRC!\%%C\" robocopy "!SRC!\%%C" "!DST!\%%C" *.lib *.dll /S %ROBO_COMMON% >nul
    if exist "!SRC!\build\%%C\" robocopy "!SRC!\build\%%C" "!DST!\%%C" *.lib *.dll /S %ROBO_COMMON% >nul
)
set /a FOUND_COUNT+=1
exit /b 0

:Bundle_OpenXLSX
call :ResolveSource VC_OPENXLSX "OpenXLSX" "OpenXLSX-NX"
if not defined SRC (
    if exist "!DEST!\OpenXLSX\include\" (
        set "SRC=!DEST!\OpenXLSX"
    )
)
if not defined SRC (
    echo [openxlsx] SKIPPED - set VC_OPENXLSX or run build_openxlsx.bat
    set /a MISS_COUNT+=1
    exit /b 0
)
set "DST=!DEST!\OpenXLSX"
call :ConfirmUpdate "openxlsx" "!SRC!" "!DST!"
if not "!DO_UPDATE!"=="1" exit /b 0
echo [openxlsx] "!SRC!" -^> "!DST!"
call :CopyIncAndArch "!SRC!" "!DST!"
set /a FOUND_COUNT+=1
exit /b 0

:Bundle_Libxls
call :ResolveSource VC_LIBXLS "libxls"
if not defined SRC (
    if exist "!DEST!\libxls\include\" (
        set "SRC=!DEST!\libxls"
    )
)
if not defined SRC (
    echo [libxls] SKIPPED - set VC_LIBXLS or run build_libxls.bat
    set /a MISS_COUNT+=1
    exit /b 0
)
set "DST=!DEST!\libxls"
call :ConfirmUpdate "libxls" "!SRC!" "!DST!"
if not "!DO_UPDATE!"=="1" exit /b 0
echo [libxls] "!SRC!" -^> "!DST!"
call :CopyIncAndArch "!SRC!" "!DST!"
set /a FOUND_COUNT+=1
exit /b 0

:Bundle_MuParser
call :ResolveSource VC_MUPARSER "muparser"
if not defined SRC (
    if exist "!DEST!\muparser\include\" (
        set "SRC=!DEST!\muparser"
    )
)
if not defined SRC (
    echo [muparser] SKIPPED - set VC_MUPARSER or run build_muparser.bat
    set /a MISS_COUNT+=1
    exit /b 0
)
set "DST=!DEST!\muparser"
call :ConfirmUpdate "muparser" "!SRC!" "!DST!"
if not "!DO_UPDATE!"=="1" exit /b 0
echo [muparser] "!SRC!" -^> "!DST!"
call :CopyIncAndArch "!SRC!" "!DST!"
set /a FOUND_COUNT+=1
exit /b 0

:Bundle_ExprTk
call :ResolveSource VC_EXPRTK "exprtk"
if not defined SRC (
    if exist "!DEST!\exprtk\include\exprtk.hpp" (
        set "SRC=!DEST!\exprtk"
    )
)
if not defined SRC (
    echo [exprtk] SKIPPED - set VC_EXPRTK or run build_exprtk.bat
    set /a MISS_COUNT+=1
    exit /b 0
)
set "DST=!DEST!\exprtk"
call :ConfirmUpdate "exprtk" "!SRC!" "!DST!"
if not "!DO_UPDATE!"=="1" exit /b 0
echo [exprtk] "!SRC!" -^> "!DST!"
if exist "!SRC!\include\exprtk.hpp" (
    if not exist "!DST!\include\" mkdir "!DST!\include"
    copy /y "!SRC!\include\exprtk.hpp" "!DST!\include\exprtk.hpp" >nul
) else if exist "!SRC!\exprtk.hpp" (
    if not exist "!DST!\include\" mkdir "!DST!\include"
    copy /y "!SRC!\exprtk.hpp" "!DST!\include\exprtk.hpp" >nul
)
set /a FOUND_COUNT+=1
exit /b 0

:Bundle_Eigen
call :ResolveSource VC_EIGEN "eigen" "eigen-3.4" "eigen3"
if not defined SRC (
    if exist "!DEST!\eigen\include\Eigen\" (
        set "SRC=!DEST!\eigen"
    )
)
if not defined SRC (
    echo [eigen] SKIPPED - set VC_EIGEN or run build_eigen.bat
    set /a MISS_COUNT+=1
    exit /b 0
)
set "DST=!DEST!\eigen"
call :ConfirmUpdate "eigen" "!SRC!" "!DST!"
if not "!DO_UPDATE!"=="1" exit /b 0
echo [eigen] "!SRC!" -^> "!DST!"
if exist "!SRC!\include\Eigen\" (
    robocopy "!SRC!\include" "!DST!\include" /S %ROBO_COMMON% /XF CMakeLists.txt >nul
) else if exist "!SRC!\Eigen\" (
    robocopy "!SRC!\Eigen" "!DST!\include\Eigen" /S %ROBO_COMMON% /XF CMakeLists.txt >nul
    if exist "!SRC!\unsupported\Eigen\" robocopy "!SRC!\unsupported\Eigen" "!DST!\include\unsupported\Eigen" /S %ROBO_COMMON% /XF CMakeLists.txt >nul
)
set /a FOUND_COUNT+=1
exit /b 0

:Bundle_Optional
call :ResolveSource "%~1" "%~2"
if not defined SRC (
    if exist "!DEST!\%~3\include\" (
        set "SRC=!DEST!\%~3"
    )
)
if not defined SRC exit /b 0
set "DST=!DEST!\%~3"
call :ConfirmUpdate "%~2" "!SRC!" "!DST!"
if not "!DO_UPDATE!"=="1" exit /b 0
echo [%~2] "!SRC!" -^> "!DST!"
call :CopyIncAndArch "!SRC!" "!DST!"
if exist "!SRC!\lib\" robocopy "!SRC!\lib" "!DST!\lib" *.lib /S %ROBO_COMMON% >nul
if exist "!SRC!\bin\" robocopy "!SRC!\bin" "!DST!\bin" *.dll /S %ROBO_COMMON% >nul
set /a FOUND_COUNT+=1
exit /b 0

REM ============================================================================
REM Helpers
REM ============================================================================

:TcDestSuffix
REM Append _<toolchain> unless DEST already ends with it.
set "_SFX=_!BUNDLE_TC!"
set "_LEN=0"
for %%P in (ucrt64:7 mingw32:8 clang64:8 clangarm64:11 llvm-mingw:11) do (
    for /f "tokens=1,2 delims=:" %%a in ("%%P") do if /i "%%a"=="!BUNDLE_TC!" set "_LEN=%%b"
)
set "_TAIL="
for %%n in (!_LEN!) do set "_TAIL=!DEST:~-%%n!"
if /i not "!_TAIL!"=="!_SFX!" set "DEST=!DEST!!_SFX!"
exit /b 0

:ConfirmUpdate
set "DO_UPDATE=0"
set "_LBL=%~1"
set "_CHK_S=%~2"
set "_CHK_D=%~3"
for %%I in ("!_CHK_S!") do set "_NS=%%~fI"
for %%I in ("!_CHK_D!") do set "_ND=%%~fI"
if "!_NS:~-1!"=="\" set "_NS=!_NS:~0,-1!"
if "!_ND:~-1!"=="\" set "_ND=!_ND:~0,-1!"
if /i "!_NS!"=="!_ND!" (
    echo [!_LBL!] Already in place at "!_ND!" ^(skipped self-copy^).
    set /a FOUND_COUNT+=1
    exit /b 0
)
if not exist "!_CHK_D!\" (
    set "DO_UPDATE=1"
    exit /b 0
)
if "!SKIP_ALL!"=="1" (
    echo [!_LBL!] Skipped update ^("!_CHK_D!" already exists^).
    set /a SKIP_COUNT+=1
    exit /b 0
)
if "!UPDATE_ALL!"=="1" (
    set "DO_UPDATE=1"
    exit /b 0
)
set "_ANS="
set /p "_ANS=[!_LBL!] '!_CHK_D!' already exists. Update? [y=Yes / N=No / a=All / s=Skip all]: "
if /i "!_ANS!"=="y" set "DO_UPDATE=1" & exit /b 0
if /i "!_ANS!"=="yes" set "DO_UPDATE=1" & exit /b 0
if /i "!_ANS!"=="a" set "UPDATE_ALL=1" & set "DO_UPDATE=1" & exit /b 0
if /i "!_ANS!"=="all" set "UPDATE_ALL=1" & set "DO_UPDATE=1" & exit /b 0
if /i "!_ANS!"=="s" (
    set "SKIP_ALL=1"
    echo [!_LBL!] Skipped.
    set /a SKIP_COUNT+=1
    exit /b 0
)
if /i "!_ANS!"=="skip" (
    set "SKIP_ALL=1"
    echo [!_LBL!] Skipped.
    set /a SKIP_COUNT+=1
    exit /b 0
)
echo [!_LBL!] Kept existing folder.
set /a SKIP_COUNT+=1
exit /b 0

:ResolveSource
set "SRC="
set "_EV=!%~1!"
if not defined _EV goto :ResolveFallbacks
if "!_EV:~-1!"=="\" set "_EV=!_EV:~0,-1!"
if exist "!_EV!\" (
    set "SRC=!_EV!"
    exit /b 0
)
:ResolveFallbacks
for %%P in ("%~2" "%~3" "%~4" "%~5") do (
    if not "%%~P"=="" (
        if not defined LIBS_ROOT set "LIBS_ROOT=C:\CppLibs"
        if exist "!LIBS_ROOT!\%%~P\" (
            set "SRC=!LIBS_ROOT!\%%~P"
            exit /b 0
        )
    )
)
exit /b 0

:CopyIncAndArch
set "_S=%~1"
set "_D=%~2"
if exist "!_S!\include\" robocopy "!_S!\include" "!_D!\include" /S %ROBO_COMMON% >nul
if exist "!_S!\x64\" robocopy "!_S!\x64" "!_D!\x64" *.lib *.dll /S %ROBO_COMMON% >nul
if exist "!_S!\x86\" robocopy "!_S!\x86" "!_D!\x86" *.lib *.dll /S %ROBO_COMMON% >nul
if exist "!_S!\lib\" robocopy "!_S!\lib" "!_D!\lib" *.lib *.dll /S %ROBO_COMMON% >nul
if exist "!_S!\bin\" robocopy "!_S!\bin" "!_D!\bin" *.dll /S %ROBO_COMMON% >nul
exit /b 0
