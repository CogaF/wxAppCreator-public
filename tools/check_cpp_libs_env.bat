@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem ============================================================================
rem check_cpp_libs_env.bat
rem Audits Global (Machine / HKLM) environment variables against C:\CppLibs
rem (does NOT read or write HKCU User environment variables).
rem
rem Features:
rem   1. Checks all 34 known wxAppCreator libraries (HKLM env var + folder +
rem      headers + x64/x86 Release/Debug binaries).
rem   2. Scans for any extra library folders in CppLibs and maps them to
rem      VC_<UPPERCASE_NAME> automatically.
rem   3. Lists present/missing/incomplete/stale libraries and proposes missing or
rem      stale Global (Machine) env vars, with confirmation before setx ... /M.
rem
rem Usage:
rem   check_cpp_libs_env.bat [libs_root] [-y] [--toolchain <name>]
rem   Defaults: libs_root = C:\CppLibs
rem   --toolchain ucrt64|mingw32|clang64|clangarm64|llvm-mingw (or the
rem   WXAC_TOOLCHAIN environment variable) audits "<libs_root>_<toolchain>"
rem   instead: headers + <arch>\<config>\lib\*.a; no env vars are read or
rem   proposed in that mode. See docs\COMPILERS.md.
rem ============================================================================

set "AUTO_YES=0"
set "LIBS_ROOT="
set "CK_TC="
set "_TC_SKIP=0"
for %%A in (%*) do (
    if "!_TC_SKIP!"=="1" (
        set "CK_TC=%%~A"
        set "_TC_SKIP=0"
    ) else if /i "%%~A"=="--toolchain" (
        set "_TC_SKIP=1"
    ) else if /i "%%~A"=="-y" (
        set "AUTO_YES=1"
    ) else if /i "%%~A"=="/y" (
        set "AUTO_YES=1"
    ) else if not defined LIBS_ROOT (
        set "LIBS_ROOT=%%~fA"
    )
)
if not defined LIBS_ROOT set "LIBS_ROOT=C:\CppLibs"
if "!LIBS_ROOT:~-1!"=="\" set "LIBS_ROOT=!LIBS_ROOT:~0,-1!"

if not defined CK_TC if defined WXAC_TOOLCHAIN set "CK_TC=!WXAC_TOOLCHAIN!"
if not defined CK_TC set "CK_TC=msvc"
set "_TC_OK=0"
for %%T in (msvc ucrt64 mingw32 clang64 clangarm64 llvm-mingw) do if /i "!CK_TC!"=="%%T" (
    set "CK_TC=%%T"
    set "_TC_OK=1"
)
if "!_TC_OK!"=="0" (
    echo [ERROR] Unknown toolchain "!CK_TC!". Use msvc, ucrt64, mingw32, clang64, clangarm64 or llvm-mingw.
    exit /b 1
)
if not "!CK_TC!"=="msvc" call :TcRootSuffix

set "HKLM_ENV=HKLM\SYSTEM\CurrentControlSet\Control\Session Manager\Environment"

echo ============================================================================
echo  Global (Machine) Env Var / CppLibs Auditor
echo  Libs Root : !LIBS_ROOT!
echo  Registry  : !HKLM_ENV!  (User/HKCU ignored)
if not "!CK_TC!"=="msvc" echo  Toolchain : !CK_TC!  ^(env vars not read or proposed; *.a libraries^)
echo ============================================================================

if not exist "!LIBS_ROOT!\" (
    echo [ERROR] Directory "!LIBS_ROOT!" does not exist.
    exit /b 1
)

net session >nul 2>&1
if errorlevel 1 (
    set "IS_ADMIN=0"
    echo [NOTE] Running without Administrator rights - audit works fully; setting /M env vars requires Admin.
) else (
    set "IS_ADMIN=1"
)
echo.
echo Lib / Check          ^| Global Env Var       ^| Status     ^| Details / Folder
echo ---------------------+----------------------+------------+-------------------------------------------

set /a PROP_COUNT=0
set /a OK_COUNT=0
set /a WARN_COUNT=0
set /a ABSENT_COUNT=0
set "MATCHED_DIRS=;"

rem Format: :AuditLib "<id>" "<ENV_VAR>" "<hdr_rel_candidates_semicolon>" "<kind: compiled|hdr|custom>" "<folder_candidates_semicolon>"
call :AuditLib "wxwidgets"     "WXWIN"            "include\wx\wx.h"                                   "custom"   "wxWidgets;wxWidgets-3.3.3;wxWidgets-3.3.2;wxWidgets-3.2.6"
call :AuditLib "boost"         "VC_BOOST"         "boost\version.hpp;include\boost\version.hpp"       "hdr"      "boost;boost_1_92_0;boost_1_90_0;boost_1_88_0;boost_1_87_0;boost_1_86_0;boost_1_85_0"
call :AuditLib "sqlite3"       "VC_SQLITE"        "include\sqlite3.h;sqlite3.h"                       "compiled" "SQLite3;sqlite3;sqlite"
call :AuditLib "sqlite3mc"     "VC_SQLITE_3MC"    "include\sqlite3mc.h;sqlite3mc.h"                   "compiled" "SQLite3MC;sqlite3mc"
call :AuditLib "serial"        "VC_WJWWOOD_SERIAL" "include\serial\serial.h"                          "compiled" "wjwwood_serial;serial"
call :AuditLib "lua"           "VC_LUA"           "include\lua.h;Builds\include\lua.h"                "custom"   "libLua\Lua_builder\Builds;libLua\Lua_builder;lua-5.4;lua"
call :AuditLib "libsodium"     "VC_SODIUM"        "include\sodium.h"                                  "compiled" "libsodium;sodium"
call :AuditLib "openssl"       "VC_OPENSSL"       "include\openssl\ssl.h;x64\include\openssl\ssl.h;x86\include\openssl\ssl.h" "custom"   "openssl;OpenSSL"
call :AuditLib "podofo"        "VC_PODOFO"        "include\podofo\podofo.h;shared\x64\Release\include\podofo\podofo.h;static\x64\Release\include\podofo\podofo.h;x64\Release\include\podofo\podofo.h;src\podofo\podofo.h" "custom" "podofo;PoDoFo"
call :AuditLib "libusb"        "VC_LIBUSB"        "include\libusb-1.0\libusb.h;include\libusb.h"      "custom"   "libusb"
call :AuditLib "wxgraph"       "VC_WXGRAPH"       "include\wxGraph\GraphViewPanel.h;build\include\wxGraph\GraphViewPanel.h" "custom" "wxGraph;wxgraph"
call :AuditLib "openxlsx"      "VC_OPENXLSX"      "include\OpenXLSX\OpenXLSX.hpp;include\OpenXLSX.hpp" "compiled" "OpenXLSX;openxlsx;OpenXLSX-NX"
call :AuditLib "libxls"        "VC_LIBXLS"        "include\xls.h"                                     "compiled" "libxls;xlsreader"
call :AuditLib "muparser"      "VC_MUPARSER"      "include\muParser.h"                                "compiled" "muparser"
call :AuditLib "exprtk"        "VC_EXPRTK"        "include\exprtk.hpp;exprtk.hpp"                     "hdr"      "exprtk"
call :AuditLib "eigen"         "VC_EIGEN"         "include\Eigen\Dense;Eigen\Dense"                   "hdr"      "eigen;eigen3;eigen-3.4"
call :AuditLib "zlib"          "VC_ZLIB"          "include\zlib.h"                                    "compiled" "zlib"
call :AuditLib "freetype"      "VC_FREETYPE"      "include\ft2build.h;include\freetype2\ft2build.h"   "compiled" "freetype"
call :AuditLib "zstd"          "VC_ZSTD"          "include\zstd.h"                                    "compiled" "zstd"
call :AuditLib "minizip"       "VC_MINIZIP"       "include\mz.h;include\minizip-ng\mz.h;include\minizip\zip.h" "compiled" "minizip;minizip-ng"
call :AuditLib "libpng"        "VC_LIBPNG"        "include\png.h;include\libpng16\png.h;include\libpng18\png.h" "compiled" "libpng"
call :AuditLib "libjpeg"       "VC_LIBJPEG"       "include\jpeglib.h"                                 "compiled" "libjpeg;libjpeg-turbo;jpeg"
call :AuditLib "stb"           "VC_STB"           "include\stb_image.h;include\stb\stb_image.h"       "hdr"      "stb"
call :AuditLib "nlohmann_json" "VC_NLOHMANN_JSON" "include\nlohmann\json.hpp"                          "hdr"      "nlohmann_json;nlohmann-json;json"
call :AuditLib "yyjson"        "VC_YYJSON"        "include\yyjson.h"                                  "compiled" "yyjson"
call :AuditLib "pugixml"       "VC_PUGIXML"       "include\pugixml.hpp"                               "compiled" "pugixml"
call :AuditLib "capstone"      "VC_CAPSTONE"      "include\capstone\capstone.h"                       "compiled" "capstone"
call :AuditLib "pocketfft"     "VC_POCKETFFT"     "include\pocketfft_hdronly.h;include\pocketfft\pocketfft_hdronly.h" "hdr" "pocketfft"
call :AuditLib "kissfft"       "VC_KISSFFT"       "include\kiss_fft.h;include\kiss_fftr.h" "compiled" "kissfft"
call :AuditLib "spectra"       "VC_SPECTRA"       "include\Spectra\SymEigsSolver.h"                   "hdr"      "spectra"
call :AuditLib "glm"           "VC_GLM"           "include\glm\glm.hpp"                               "hdr"      "glm"
call :AuditLib "nanomodbus"    "VC_NANOMODBUS"    "include\nanomodbus.h"                              "compiled" "nanomodbus"
call :AuditLib "libcurl"       "VC_CURL"          "include\curl\curl.h"                               "compiled" "libcurl;curl"
call :AuditLib "fmt"           "VC_FMT"           "include\fmt\core.h"                                "compiled" "fmt"
call :AuditLib "spdlog"        "VC_SPDLOG"        "include\spdlog\spdlog.h"                           "compiled" "spdlog"
call :AuditLib "bit7z"         "VC_BIT7Z"         "include\bit7z\bit7z.hpp;include\bit7z\bitarchivewriter.hpp" "compiled" "bit7z"
call :AuditLib "taskflow"      "VC_TASKFLOW"      "include\taskflow\taskflow.hpp"                     "hdr"      "taskflow"
call :AuditLib "onetbb"        "VC_TBB"           "include\oneapi\tbb.h"                              "compiled" "onetbb;tbb"
call :AuditLib "abseil"        "VC_ABSEIL"        "include\absl\strings\string_view.h"                "compiled" "abseil;abseil-cpp"
call :AuditLib "mimalloc"      "VC_MIMALLOC"      "include\mimalloc.h"                                "compiled" "mimalloc"
call :AuditLib "cli11"         "VC_CLI11"         "include\CLI\CLI.hpp"                               "hdr"      "cli11;CLI11"
call :AuditLib "doctest"       "VC_DOCTEST"       "include\doctest\doctest.h"                         "hdr"      "doctest"
call :AuditLib "nanobench"     "VC_NANOBENCH"     "include\nanobench.h"                               "hdr"      "nanobench"
call :AuditLib "llama_cpp"     "VC_LLAMA_CPP"     "include\llama.h"                                   "compiled" "llama_cpp;llama.cpp"
call :AuditLib "whisper_cpp"   "VC_WHISPER_CPP"   "include\whisper.h"                                 "compiled" "whisper_cpp;whisper.cpp"
call :AuditLib "onnxruntime"   "VC_ONNXRUNTIME"   "include\onnxruntime_cxx_api.h"                     "compiled" "onnxruntime"
call :AuditLib "opencv"        "VC_OPENCV"        "include\opencv2\core.hpp"                          "compiled" "opencv"
call :AuditLib "tesseract"     "VC_TESSERACT"     "include\tesseract\baseapi.h"                       "compiled" "tesseract"
call :AuditLib "hnswlib"       "VC_HNSWLIB"       "include\hnswlib\hnswlib.h"                         "hdr"      "hnswlib"
call :AuditLib "usearch"       "VC_USEARCH"       "include\usearch\index_dense.hpp"                   "hdr"      "usearch"
call :AuditLib "mlpack"        "VC_MLPACK"        "include\mlpack.hpp"                                "hdr"      "mlpack"
call :AuditLib "duckdb"        "VC_DUCKDB"        "include\duckdb.hpp"                                "compiled" "duckdb"
call :AuditLib "lmdb"          "VC_LMDB"          "include\lmdb.h"                                    "compiled" "lmdb"
call :AuditLib "rocksdb"       "VC_ROCKSDB"       "include\rocksdb\db.h"                              "compiled" "rocksdb"
call :AuditLib "protobuf"      "VC_PROTOBUF"      "include\google\protobuf\message.h"                 "compiled" "protobuf"
call :AuditLib "flatbuffers"   "VC_FLATBUFFERS"   "include\flatbuffers\flatbuffers.h"                 "compiled" "flatbuffers"
call :AuditLib "tomlplusplus"  "VC_TOMLPP"        "include\toml++\toml.hpp"                           "hdr"      "tomlplusplus;toml++"
call :AuditLib "yaml_cpp"      "VC_YAML_CPP"      "include\yaml-cpp\yaml.h"                           "compiled" "yaml_cpp;yaml-cpp"
call :AuditLib "cpp_httplib"   "VC_CPP_HTTPLIB"   "include\httplib.h"                                 "hdr"      "cpp_httplib;cpp-httplib"
call :AuditLib "grpc"          "VC_GRPC"          "include\grpcpp\grpcpp.h"                           "compiled" "grpc"
call :AuditLib "nng"           "VC_NNG"           "include\nng\nng.h"                                 "compiled" "nng"
call :AuditLib "zeromq"        "VC_ZEROMQ"        "include\zmq.hpp"                                   "compiled" "zeromq;libzmq"
call :AuditLib "ixwebsocket"   "VC_IXWEBSOCKET"   "include\ixwebsocket\IXWebSocket.h"                 "compiled" "ixwebsocket;IXWebSocket"
call :AuditLib "paho_mqtt"     "VC_PAHO_MQTT"     "include\mqtt\async_client.h"                       "compiled" "paho_mqtt;paho.mqtt.cpp"
call :AuditLib "imgui"         "VC_IMGUI"         "include\imgui.h"                                   "compiled" "imgui"
call :AuditLib "sdl3"          "VC_SDL3"          "include\SDL3\SDL.h"                                "compiled" "sdl3;SDL3"
call :AuditLib "opencascade"   "VC_OPENCASCADE"   "include\opencascade\gp_Pnt.hxx"                    "compiled" "opencascade;OCCT"
call :AuditLib "cgal"          "VC_CGAL"          "include\CGAL\Exact_predicates_inexact_constructions_kernel.h" "hdr" "cgal;CGAL"
call :AuditLib "assimp"        "VC_ASSIMP"        "include\assimp\Importer.hpp"                       "compiled" "assimp"
call :AuditLib "jolt"          "VC_JOLT"          "include\Jolt\Jolt.h"                               "compiled" "jolt;JoltPhysics"
call :AuditLib "ceres"         "VC_CERES"         "include\ceres\ceres.h"                             "compiled" "ceres;ceres-solver"
call :AuditLib "nlopt"         "VC_NLOPT"         "include\nlopt.hpp"                                 "compiled" "nlopt"
call :AuditLib "hdf5"          "VC_HDF5"          "include\highfive\H5File.hpp"                       "compiled" "hdf5"
call :AuditLib "ffmpeg"        "VC_FFMPEG"        "include\libavformat\avformat.h"                    "compiled" "ffmpeg"
call :AuditLib "miniaudio"     "VC_MINIAUDIO"     "include\miniaudio.h"                               "hdr"      "miniaudio"
call :AuditLib "blend2d"       "VC_BLEND2D"       "include\blend2d.h"                                 "compiled" "blend2d"
call :AuditLib "skia"          "VC_SKIA"          "include\core\SkCanvas.h"                           "compiled" "skia"
call :AuditLib "wasmtime"      "VC_WASMTIME"      "include\wasmtime.h"                                "compiled" "wasmtime"
call :AuditLib "treesitter"    "VC_TREESITTER"    "include\tree_sitter\api.h"                         "compiled" "treesitter;tree-sitter"
call :AuditLib "asmjit"        "VC_ASMJIT"        "include\asmjit\asmjit.h"                           "compiled" "asmjit"
call :AuditLib "yara"          "VC_YARA"          "include\yara.h"                                    "compiled" "yara"
call :AuditLib "llvm"          "VC_LLVM"          "include\llvm\IR\Module.h"                          "compiled" "llvm"

rem Pass 2: Check for any extra unknown folders directly inside LIBS_ROOT
for /d %%D in ("!LIBS_ROOT!\*") do (
    set "_FN=%%~nxD"
    set "_SKIP=0"
    if /i "!_FN!"=="preBuilds" set "_SKIP=1"
    if /i "!_FN!"=="_build" set "_SKIP=1"
    if /i "!_FN!"==".git" set "_SKIP=1"
    echo "!MATCHED_DIRS!" | findstr /i ";!_FN!;" >nul
    if not errorlevel 1 set "_SKIP=1"
    if /i "!_FN!"=="libLua" set "_SKIP=1"
    if "!_SKIP!"=="0" (
        call :MakeUpperEnv "!_FN!"
        call :AuditExtra "!_FN!" "!_UPPER_ENV!" "%%~fD"
    )
)

echo.
echo ============================================================================
echo  Summary: !OK_COUNT! OK, !WARN_COUNT! warnings/incomplete, !ABSENT_COUNT! not in CppLibs
echo ============================================================================

echo [NOTE] x64/x86 check verifies at least one .lib/.dll exists in each expected Release/Debug lib/dll folder; this is a quick heuristic ^("probably OK"^), not a full symbol/ABI guarantee.
echo.
if not "!CK_TC!"=="msvc" (
    echo [INFO] Toolchain !CK_TC!: global VC_* variables describe the MSVC libraries only,
    echo        so none are proposed for "!LIBS_ROOT!".
    if "!AUTO_YES!"=="0" pause
    exit /b 0
)

if !PROP_COUNT! EQU 0 (
    echo All present libraries already have valid Global ^(Machine^) environment variables!
    if "!AUTO_YES!"=="0" pause
    exit /b 0
)

echo.
echo Proposed Global ^(Machine /M^) environment variables ^(!PROP_COUNT!^):
for /L %%I in (1,1,!PROP_COUNT!) do (
    echo   [%%I] !PROP_VAR_%%I! = !PROP_PATH_%%I!   ^(!PROP_REASON_%%I!^)
)
echo.

if "!IS_ADMIN!"=="0" (
    echo [ACTION REQUIRED] Re-run this script as Administrator to apply with setx /M,
    echo or run these commands from an Elevated ^(Admin^) Prompt:
    for /L %%I in (1,1,!PROP_COUNT!) do (
        echo   setx !PROP_VAR_%%I! "!PROP_PATH_%%I!" /M
    )
    if "!AUTO_YES!"=="0" pause
    exit /b 0
)

set "DO_APPLY=0"
set "SELECT_MODE=0"
if "!AUTO_YES!"=="1" (
    set "DO_APPLY=1"
) else (
    set /p "_ANS=Apply missing/updated Global env vars now? [y=Yes all / s=Select one-by-one / N=Cancel]: "
    if /i "!_ANS!"=="y" set "DO_APPLY=1"
    if /i "!_ANS!"=="yes" set "DO_APPLY=1"
    if /i "!_ANS!"=="s" (
        set "DO_APPLY=1"
        set "SELECT_MODE=1"
    )
)

if "!DO_APPLY!"=="0" (
    echo Cancelled; registry left unchanged.
    exit /b 0
)

echo.
set /a APPLIED=0
for /L %%I in (1,1,!PROP_COUNT!) do (
    set "_DO_ONE=1"
    if "!SELECT_MODE!"=="1" (
        set "_DO_ONE=0"
        set /p "_A1=Set Global !PROP_VAR_%%I! = !PROP_PATH_%%I! ? [y/N]: "
        if /i "!_A1!"=="y" set "_DO_ONE=1"
        if /i "!_A1!"=="yes" set "_DO_ONE=1"
    )
    if "!_DO_ONE!"=="1" (
        setx !PROP_VAR_%%I! "!PROP_PATH_%%I!" /M >nul
        if errorlevel 1 (
            echo [FAILED] setx !PROP_VAR_%%I! /M failed.
        ) else (
            echo [SET]    !PROP_VAR_%%I! = !PROP_PATH_%%I!
            set /a APPLIED+=1
        )
    )
)

echo.
echo Applied !APPLIED! Global ^(Machine^) environment variable^(s^).
echo NOTE: Restart already-open IDEs/terminals ^(VS / wxAppCreator^) to pick up updated Machine env vars.
if "!AUTO_YES!"=="0" pause
exit /b 0

rem ============================================================================
rem Subroutines
rem ============================================================================

:AuditLib
set "_ID=%~1"
set "_EV=%~2"
set "_HDRS=%~3"
set "_KIND=%~4"
set "_CANDS=%~5"

call :QueryMachineVar "!_EV!"

rem Find first matching folder inside LIBS_ROOT
set "_DISK_DIR="
set "_C=!_CANDS!"
:LoopCands
for /f "tokens=1* delims=;" %%X in ("!_C!") do (
    if not defined _DISK_DIR if exist "!LIBS_ROOT!\%%~X\" (
        set "_DISK_DIR=!LIBS_ROOT!\%%~X"
        for %%P in ("!LIBS_ROOT!\%%~X") do set "MATCHED_DIRS=!MATCHED_DIRS!%%~nxP;"
    )
    set "_C=%%Y"
)
if defined _C goto :LoopCands

rem Record top-level folder aliases too so Pass 2 skips them cleanly
set "_C2=!_CANDS!"
:LoopRecordTop
for /f "tokens=1* delims=;" %%X in ("!_C2!") do (
    for /f "tokens=1 delims=\" %%T in ("%%~X") do set "MATCHED_DIRS=!MATCHED_DIRS!%%~T;"
    set "_C2=%%Y"
)
if defined _C2 goto :LoopRecordTop

set "_TARGET_DIR="
if defined _CUR_VAL if exist "!_CUR_VAL!\" set "_TARGET_DIR=!_CUR_VAL!"
if not defined _TARGET_DIR set "_TARGET_DIR=!_DISK_DIR!"

if not defined _CUR_VAL if not defined _DISK_DIR (
    set /a ABSENT_COUNT+=1
    call :PrintRow "!_ID!" "!_EV!" "NOT FOUND" "No Global env var + no folder in CppLibs"
    exit /b 0
)

call :CheckFiles "!_TARGET_DIR!" "!_HDRS!" "!_KIND!"

if not "!CK_TC!"=="msvc" (
    if "!FILE_OK!"=="1" (
        set /a OK_COUNT+=1
        call :PrintRow "!_ID!" "-" "OK" "!_DISK_DIR! [!FILE_STATUS!]"
    ) else (
        set /a WARN_COUNT+=1
        call :PrintRow "!_ID!" "-" "CHECK" "!_DISK_DIR! [!FILE_STATUS!]"
    )
    exit /b 0
)

if not defined _CUR_VAL (
    set /a WARN_COUNT+=1
    call :ProposeVar "!_EV!" "!_DISK_DIR!" "Missing Global var (!FILE_STATUS!)"
    call :PrintRow "!_ID!" "!_EV!" "UNSET" "Folder exists: !_DISK_DIR! [!FILE_STATUS!]"
    exit /b 0
)

if not exist "!_CUR_VAL!\" (
    set /a WARN_COUNT+=1
    if defined _DISK_DIR (
        call :ProposeVar "!_EV!" "!_DISK_DIR!" "Global var broken (!_CUR_VAL!)"
        call :PrintRow "!_ID!" "!_EV!" "BROKEN" "Points to missing '!_CUR_VAL!'; found '!_DISK_DIR!' [!FILE_STATUS!]"
    ) else (
        call :PrintRow "!_ID!" "!_EV!" "BROKEN" "Points to missing '!_CUR_VAL!' (no folder in CppLibs)"
    )
    exit /b 0
)

if "!FILE_OK!"=="1" (
    set /a OK_COUNT+=1
    call :PrintRow "!_ID!" "!_EV!" "OK" "!_CUR_VAL! [!FILE_STATUS!]"
) else (
    set /a WARN_COUNT+=1
    call :PrintRow "!_ID!" "!_EV!" "CHECK" "!_CUR_VAL! [!FILE_STATUS!]"
)
exit /b 0

:AuditExtra
set "_FN=%~1"
set "_EV=%~2"
set "_DIR=%~3"
call :QueryMachineVar "!_EV!"
call :CheckFiles "!_DIR!" "include" "extra"
if not "!CK_TC!"=="msvc" (
    set /a OK_COUNT+=1
    call :PrintRow "!_FN! (extra)" "-" "FOUND" "!_DIR! [!FILE_STATUS!]"
    exit /b 0
)
if not defined _CUR_VAL (
    set /a WARN_COUNT+=1
    call :ProposeVar "!_EV!" "!_DIR!" "Extra folder in CppLibs (!FILE_STATUS!)"
    call :PrintRow "!_FN! (extra)" "!_EV!" "UNSET" "Folder exists: !_DIR! [!FILE_STATUS!]"
) else if not exist "!_CUR_VAL!\" (
    set /a WARN_COUNT+=1
    call :ProposeVar "!_EV!" "!_DIR!" "Extra Global var broken"
    call :PrintRow "!_FN! (extra)" "!_EV!" "BROKEN" "Missing '!_CUR_VAL!'; found '!_DIR!'"
) else (
    set /a OK_COUNT+=1
    call :PrintRow "!_FN! (extra)" "!_EV!" "OK" "!_CUR_VAL! [!FILE_STATUS!]"
)
exit /b 0

:CheckFiles
set "_DIR=%~1"
set "_HDR_LIST=%~2"
set "_K=%~3"
set "FILE_OK=0"
set "HDR_OK=0"

if not defined _DIR (
    set "FILE_STATUS=no dir"
    exit /b 0
)

set "_HL=!_HDR_LIST!"
:LoopHdr
for /f "tokens=1* delims=;" %%H in ("!_HL!") do (
    if "!HDR_OK!"=="0" if exist "!_DIR!\%%~H" set "HDR_OK=1"
    set "_HL=%%I"
)
if defined _HL goto :LoopHdr
if "!HDR_OK!"=="0" if exist "!_DIR!\include\*.h" set "HDR_OK=1"
if "!HDR_OK!"=="0" if exist "!_DIR!\include\*.hpp" set "HDR_OK=1"
if "!HDR_OK!"=="0" (
    dir /s /b "!_DIR!\*.h" "!_DIR!\*.hpp" >nul 2>&1 && set "HDR_OK=1"
)

if /i "!_K!"=="hdr" (
    if "!HDR_OK!"=="1" (
        set "FILE_OK=1"
        set "FILE_STATUS=hdr:OK, header-only"
    ) else (
        set "FILE_STATUS=hdr:MISSING"
    )
    exit /b 0
)

if /i "!_K!"=="compiled" if not "!CK_TC!"=="msvc" goto :CheckFilesTc
if /i "!_K!"=="compiled" (
    set /a _X64=0
    set /a _X86=0
    if exist "!_DIR!\x64\Release\lib\*.lib" ( set /a _X64+=1 ) else if exist "!_DIR!\x64\Release\*.lib" ( set /a _X64+=1 ) else if exist "!_DIR!\lib\x64\Release\*.lib" ( set /a _X64+=1 )
    if exist "!_DIR!\x64\Debug\lib\*.lib"   ( set /a _X64+=1 ) else if exist "!_DIR!\x64\Debug\*.lib"   ( set /a _X64+=1 ) else if exist "!_DIR!\lib\x64\Debug\*.lib"   ( set /a _X64+=1 )
    if exist "!_DIR!\x64\Release\dll\*.dll" ( set /a _X64+=1 ) else if exist "!_DIR!\x64\Release\dll\*.lib" ( set /a _X64+=1 )
    if exist "!_DIR!\x64\Debug\dll\*.dll"   ( set /a _X64+=1 ) else if exist "!_DIR!\x64\Debug\dll\*.lib"   ( set /a _X64+=1 )

    if exist "!_DIR!\x86\Release\lib\*.lib" ( set /a _X86+=1 ) else if exist "!_DIR!\x86\Release\*.lib" ( set /a _X86+=1 ) else if exist "!_DIR!\Win32\Release\*.lib" ( set /a _X86+=1 ) else if exist "!_DIR!\lib\Win32\Release\*.lib" ( set /a _X86+=1 )
    if exist "!_DIR!\x86\Debug\lib\*.lib"   ( set /a _X86+=1 ) else if exist "!_DIR!\x86\Debug\*.lib"   ( set /a _X86+=1 ) else if exist "!_DIR!\Win32\Debug\*.lib"   ( set /a _X86+=1 ) else if exist "!_DIR!\lib\Win32\Debug\*.lib"   ( set /a _X86+=1 )
    if exist "!_DIR!\x86\Release\dll\*.dll" ( set /a _X86+=1 ) else if exist "!_DIR!\x86\Release\dll\*.lib" ( set /a _X86+=1 )
    if exist "!_DIR!\x86\Debug\dll\*.dll"   ( set /a _X86+=1 ) else if exist "!_DIR!\x86\Debug\dll\*.lib"   ( set /a _X86+=1 )

    set /a _N=!_X64!+!_X86!
    if !_N! EQU 0 (
        if exist "!_DIR!\lib\*.lib" set /a _N=1
    )
    if "!HDR_OK!"=="1" if !_X64! EQU 4 if !_X86! EQU 4 (
        set "FILE_OK=1"
        set "FILE_STATUS=hdr:OK, x64:4/4 x86:4/4 prob OK"
        exit /b 0
    )
    if "!HDR_OK!"=="1" if !_N! GTR 0 (
        set "FILE_OK=1"
        if !_X86! EQU 0 (
            set "FILE_STATUS=hdr:OK, x64:!_X64!/4 x86:0/4 no x86"
        ) else (
            set "FILE_STATUS=hdr:OK, x64:!_X64!/4 x86:!_X86!/4 partial"
        )
        exit /b 0
    )
    if "!HDR_OK!"=="1" (
        set "FILE_STATUS=hdr:OK, lib:MISSING"
        exit /b 0
    )
    set "FILE_STATUS=hdr:MISSING, x64:!_X64!/4 x86:!_X86!/4"
    exit /b 0
)

rem Custom layout libs (wxwidgets, podofo, libusb, openssl, lua, wxgraph, extra)
set "LIB_ANY=0"
dir /s /b "!_DIR!\*.lib" >nul 2>&1 && set "LIB_ANY=1"
if not "!CK_TC!"=="msvc" dir /s /b "!_DIR!\*.a" >nul 2>&1 && set "LIB_ANY=1"
if /i "!_K!"=="extra" (
    if "!HDR_OK!"=="1" (
        set "FILE_OK=1"
        if "!LIB_ANY!"=="1" ( set "FILE_STATUS=hdr+lib OK" ) else ( set "FILE_STATUS=hdr OK" )
        exit /b 0
    )
    if "!LIB_ANY!"=="1" (
        set "FILE_OK=1"
        set "FILE_STATUS=lib found"
        exit /b 0
    )
    set "FILE_STATUS=empty/unbuilt"
    exit /b 0
)

if "!HDR_OK!"=="1" if "!LIB_ANY!"=="1" (
    set "FILE_OK=1"
    set "FILE_STATUS=hdr:OK, libs:OK"
    exit /b 0
)
if "!HDR_OK!"=="1" (
    set "FILE_STATUS=hdr:OK, libs:MISSING"
    exit /b 0
)
set "FILE_STATUS=hdr:MISSING"
exit /b 0

:CheckFilesTc
rem Toolchain roots: MinGW/Clang archives, <arch>\<config>\lib\*.a
set /a _N=0
set "_ARCHS="
for %%a in (x64 x86 arm64) do (
    set "_HIT=0"
    for %%c in (Release Debug) do if exist "!_DIR!\%%a\%%c\lib\*.a" (
        set /a _N+=1
        set "_HIT=1"
    )
    if "!_HIT!"=="1" set "_ARCHS=!_ARCHS! %%a"
)
if "!HDR_OK!"=="1" if !_N! GTR 0 (
    set "FILE_OK=1"
    set "FILE_STATUS=hdr:OK, .a:!_N! arch/config -!_ARCHS!"
    exit /b 0
)
if "!HDR_OK!"=="1" (
    set "FILE_STATUS=hdr:OK, .a:MISSING"
    exit /b 0
)
set "FILE_STATUS=hdr:MISSING, .a:!_N!"
exit /b 0

:TcRootSuffix
rem Append _<toolchain> to LIBS_ROOT unless it already ends with it.
set "_SFX=_!CK_TC!"
set "_LEN=0"
for %%P in (ucrt64:7 mingw32:8 clang64:8 clangarm64:11 llvm-mingw:11) do (
    for /f "tokens=1,2 delims=:" %%a in ("%%P") do if /i "%%a"=="!CK_TC!" set "_LEN=%%b"
)
set "_TAIL="
for %%n in (!_LEN!) do set "_TAIL=!LIBS_ROOT:~-%%n!"
if /i not "!_TAIL!"=="!_SFX!" set "LIBS_ROOT=!LIBS_ROOT!!_SFX!"
exit /b 0

:QueryMachineVar
set "_CUR_VAL="
if not "!CK_TC!"=="msvc" exit /b 0
for /f "tokens=1,2,*" %%X in ('reg query "!HKLM_ENV!" /v "%~1" 2^>nul ^| findstr /i "REG_"') do (
    set "_CUR_VAL=%%Z"
)
exit /b 0

:ProposeVar
set /a PROP_COUNT+=1
set "PROP_VAR_!PROP_COUNT!=%~1"
set "PROP_PATH_!PROP_COUNT!=%~2"
set "PROP_REASON_!PROP_COUNT!=%~3"
exit /b 0

:MakeUpperEnv
set "_IN=%~1"
set "_IN=!_IN:-=_!"
set "_IN=!_IN:.=_!"
set "_IN=!_IN: =_!"
for %%L in (A B C D E F G H I J K L M N O P Q R S T U V W X Y Z) do (
    set "_IN=!_IN:%%L=%%L!"
)
set "_UPPER_ENV=VC_!_IN!"
exit /b 0

:PrintRow
set "_C1=%~1                    "
set "_C2=%~2                    "
set "_C3=%~3          "
echo !_C1:~0,20! ^| !_C2:~0,20! ^| !_C3:~0,10! ^| %~4
exit /b 0
