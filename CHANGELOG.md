# Changelog

Version `MAJOR.MINOR.PATCH`, `cN` = commit number (`git rev-list --count HEAD` - 1).

## 0.11.8 - unreleased
- c157: Add `installer/build_installer_linux.sh` to build static-wxWidgets Release GUI+CLI `.deb` and `.tar.gz` installers (archiving to `.7z` if ≥ 20 MB) targeting `glibc >= 2.35`, and fix `-Werror=unused-function` on `probeMsvcArchSummary` in `DependencyDoctorPanel.cpp`.

## 0.11.7 - unreleased
- c156: Mark `whisper_cpp` as `x64Only` in `libraries/whisper_cpp.json` and guard `WhisperHelper.cpp` against `_M_IX86` so Win32 builds link cleanly.

## 0.11.6 - unreleased
- c155: Mark `yara` (`libyara64.lib`) as `x64Only` in `libraries/yara.json` so Win32 builds skip it cleanly instead of failing with `LNK1181`.

## 0.11.5 - unreleased
- c154: Guard `ceres/ceres.h` on `__has_include(<absl/log/absl_check.h>)` in `CadPhysicsMediaShowcasePanel.h` and mark `ceres` as `x64Only` (requiring `abseil`) in `libraries/ceres.json` to fix Win32 builds.

## 0.11.4 - unreleased
- c153: Skip `ceres::Problem` in MSVC Debug builds in `CadPhysicsMediaShowcasePanel.h` to prevent Release-only Ceres/Abseil `raw_hash_set.h` assertions and `~ProblemImpl()` crash on startup.

## 0.11.3 - unreleased
- c152: Skip `absl::flat_hash_map` in MSVC Debug builds in `SystemsPerfShowcasePanel.h` to prevent `raw_hash_set.h` assertion from Release-only Abseil/Ceres ABI mismatch on startup.

## 0.11.2 - unreleased
- c151: Switch `wxAppCreator` (`creator/`, `engine/`) and `skeleton/` (`wxAppTemplate`) to `MPL-2.0`, add `NOTICE` attribution file, update `CreatorAboutDialog`, and emit `NOTICE` in generated projects via `Generator.cpp`.

## 0.11.1 - unreleased
- c150: Skip LLVM `IRBuilder` execution in MSVC Debug builds in `SystemsPerfShowcasePanel.h` to prevent Release-only LLVM ABI/CRT crash during app startup.

## 0.11.0 - unreleased
- c149: Add Linux support in `DependencyDoctorPanel` (`gcc`/`clang` toolchains, `tools/check_compilers.sh`, `tools/build_lib_linux.sh`, `~/.config/wxAppCreator/env.sh` persistence, POSIX process streaming) and cross-platform `VC_*` library resolution in `Generator` (`CMakeLists.txt`, VS Code `.vscode/*.json`, Code::Blocks `.cbp`).
- c148: Fix Tree-sitter API compatibility (`ts_parser_language`/`ts_parser_reset`) in `SystemsPerfShowcasePanel.h`.

## 0.10.5 - unreleased
- c147: Fix Tesseract OCR dangling-pointer crash in `OpenCvShowcasePanel.h`, fix OpenCV 3D graph coordinate occlusion in `MathShowcasePanel.h`, and upgrade stub showcase demos (GLEW, FreeGLUT, GLFW, SDL3, FFmpeg, IXWebSocket, Paho MQTT, mimalloc, Tree-sitter).

## 0.10.4 - unreleased
- c146: Strip hardcoded personal `K:\Data\CppLibs` paths from build/bundle/installer scripts (use `DEPS_ROOT` / `LIBS_ROOT` / generic `C:\CppLibs`), update `README.md` with current features, configuration, commercial prebuilt-libraries notice, and `wxAppCreator-libs.7z` SHA-256 checksum.

## 0.10.3 - unreleased
- c145: Add folder alias matching (`libLua`, `wjwwood_serial`, `wxWidgets`) and fallback metadata for extra `CppLibs` folders (`Lua_builder`, `NI_VISA`, `VISA`, `pgsql`, `zmq`) in `tools/generate_bundle_docs.ps1` so all 90+ folders in `K:\Data\CppLibs` are documented in `THIRD-PARTY-NOTICES.md`, `BUILD_INSTRUCTIONS.md`, and `LICENSES/`.

## 0.10.2 - unreleased
- c144: Replace UTF-8 em-dashes (`—`) with ASCII hyphens (`-`) in `tools/generate_bundle_docs.ps1` so Windows PowerShell 5.1 does not misparse UTF-8 bytes as smart quotes.

## 0.10.1 - unreleased
- c143: Stage `LICENSE.md`, `THIRD-PARTY-NOTICES.md`, `BUILD_INSTRUCTIONS.md`, and `LICENSES/` into `installer/Output/wxAppCreator-libs.7z` in `installer/pack_libs.ps1` (with `-DocsOutDir` / `-OnlyFolders` in `tools/generate_bundle_docs.ps1`) and output `--7z` from `tools/bundle_lib_dependencies.bat` directly to `installer/Output/wxAppCreator-libs.7z`.

## 0.10.0 - unreleased
- c142: Add `tools/generate_bundle_docs.ps1` and wire it into `tools/bundle_lib_dependencies.bat` (plus `--7z` packing and `glew`/`freeglut`/`glfw` bundling) so every `lib_dependencies` bundle / `.7z` includes `LICENSE.md`, `LICENSES/<lib>/` (upstream license files), `THIRD-PARTY-NOTICES.md`, and `BUILD_INSTRUCTIONS.md`; add root `THIRD-PARTY-NOTICES.md` for `wxAppCreator`.

## 0.9.9 - unreleased
- c141: Add `hasMixedCeresAbseil()` check in `creator/DependencyDoctorPanel.cpp` so Deps Doctor does not skip `ceres` on Build/Resume when stale cross-config `absl*.lib` / `abseil*.dll` files are present.

## 0.9.8 - unreleased
- c140: Detect mixed Release/Debug `absl*.lib` / `abseil*.dll` files in `tools/build_ceres.bat` so Build/Resume automatically rebuilds `ceres` and deletes stale cross-config `absl*.lib` / `abseil*.dll` files instead of skipping.

## 0.9.7 - unreleased
- c139: Silence third-party MSVC compiler warnings (`C4390`, `C4804` via `DisableSpecificWarnings`) and linker warnings (`LNK4006`, `LNK4088` via `/ignore:4006 /ignore:4088`) in generated `.vcxproj` files (`engine/src/Generator.cpp`), and stage `abseil` per configuration (`!STAGE_ABSL!_Release` / `!STAGE_ABSL!_Debug`) in `tools/build_ceres.bat` so Release `absl*.lib` files are not copied into `ceres\...\Debug\lib`.

## 0.9.6 - unreleased
- c138: Link static `rocksdb.lib` (`x64\<Config>\lib`) ahead of `dll` in `engine/src/Generator.cpp` (and add `-DCMAKE_WINDOWS_EXPORT_ALL_SYMBOLS=ON` in `tools/build_rocksdb.bat`) because RocksDB's Windows DLL omits C++ class exports.

## 0.9.5 - unreleased
- c137: Emit `ROCKSDB_DLL`, `PAHO_MQTTPP_IMPORTS`, and `/FORCE:MULTIPLE` (when `skia` is enabled) for `LinkKind == 'dll'` in `engine/src/Generator.cpp` to fix `Release_DLL` and `Debug_DLL` linking.

## 0.9.4 - unreleased
- c136: Check `maybeRunGlMirrorFromArgs(argc, argv)` before `wxApp::OnInit()` in `skeleton/src/App.cpp` so `wxCmdLineParser` does not reject `--gl-mirror` / `--shm`.

## 0.9.3 - unreleased
- c135: Emit `GLEW_STATIC` and `FREEGLUT_STATIC` for `LinkKind == 'lib'` in `engine/src/Generator.cpp` (fixes `__imp_glewInit` / `__imp_glewExperimental` unresolved externals), and guard `MINIAUDIO_IMPLEMENTATION` with `CADMEDIA_NO_MINIAUDIO_IMPL` in `skeleton/src/App.cpp` and `CadPhysicsMediaShowcasePanel.h`.

## 0.9.2 - unreleased
- c134: Replace deprecated OpenCASCADE `Standard_Integer`/`Standard_Real`/`Standard_True`/`Standard_False` with `int`/`double`/`true`/`false` in `skeleton/src/OcctHelper.cpp`, and fix `ObjLayerPairFilter::ShouldCollide` (`Layers::MOVING`) in `skeleton/include/CadPhysicsMediaShowcasePanel.h`.

## 0.9.1 - unreleased
- c133: Add `modules/glew/module.json`, `modules/freeglut/module.json`, and `modules/glfw/module.json` (`APP_WITH_GLEW`, `APP_WITH_FREEGLUT`, `APP_WITH_GLFW`) so `glew`, `freeglut`, and `glfw` checkboxes stay enabled in `WizardFrame`.

## 0.9.0 - unreleased
- c132: Add autonomous child-process OpenGL mirror (`--gl-mirror=glfw|freeglut --shm=<id>`) with bidirectional Windows shared-memory camera sync (`GlMirrorShared`, `maybeRunGlMirrorFromArgs`) in `skeleton/include/CadPhysicsMediaShowcasePanel.h`, hooked into `skeleton/src/App.cpp` and `engine/src/Generator.cpp`.

## 0.8.10 - unreleased
- c131: Add interactive **2D DXF Viewer** (`wxWidgets Native` / `Skia` / `OpenCV` / `Blend2D` engine selector) and **3D STEP / Mesh Viewer** (`OpenCASCADE` `occtLoadStepMesh` + `Assimp`, with `wxWidgets Native` / `OpenCV` / `OpenGL (wxGLCanvas)` engine selector) in `skeleton/include/CadPhysicsMediaShowcasePanel.h`, `OcctHelper.h`, and `OcctHelper.cpp`.

## 0.8.9 - unreleased
- c130: Add FreeGLUT vs GLFW conflict-resolution prompt in `creator/WizardFrame.cpp` and wire `glew`, `freeglut`, and `glfw` into `engine/src/Generator.cpp`.

## 0.8.8 - unreleased
- c129: Add `glew`, `freeglut`, and `glfw` library manifests (`libraries/*.json`), `tools/download_*.bat`, `tools/build_*.bat`, and `VC_GLEW` / `VC_FREEGLUT` / `VC_GLFW` entries in `installer/libs_env_wizard.ps1`.

## 0.8.7 - unreleased
- c128: Fix `reattachMetrics()` sizer assertion (`GetContainingSizer()->Detach`) in `creator/DependencyDoctorPanel.cpp`, and replace `cv::putText` calls in `skeleton/include/MathShowcasePanel.h` and `skeleton/include/OpenCvShowcasePanel.h` with deferred `wxDC::DrawText` overlays to avoid HarfBuzz ABI crashes when `skia.lib` is also linked.

## 0.8.6 - unreleased
- c127: Add missing `#include <pdhmsg.h>` for `PDH_MORE_DATA` in `creator/DependencyDoctorPanel.cpp`.

## 0.8.5 - unreleased
- c126: Use `VariantChangeType(..., VT_R8)` in `TempProbe::readVariantDouble`, add PDH Thermal Zone and `Win32_TemperatureProbe` sensors, and log one-time diagnostic results in `creator/DependencyDoctorPanel.cpp` when no temperature sensor is available.

## 0.8.4 - unreleased
- c125: Add missing `#include <wx/frame.h>` in `creator/DependencyDoctorPanel.cpp`.

## 0.8.3 - unreleased
- c124: Make the 4 Usage Metrics action buttons equal-width (`wxGridSizer(1, 4)`) so they expand and shrink uniformly, and make `metricsContent_` a `wxScrolledWindow` (`wxHSCROLL | wxVSCROLL`) so Usage Metrics scrolls on X and Y when shrunk below minimum size.

## 0.8.2 - unreleased
- c123: Make **Usage Metrics** detachable into a floating window (`Detach Window` button) with an **Anchor Back** button in its place and automatic re-anchoring on window close; add `CoInitializeSecurity`, **CoreTemp** shared memory, and **HWiNFO64** registry sensor probes in `creator/DependencyDoctorPanel.cpp`.

## 0.8.1 - unreleased
- c122: Remove `.wxac_src_rev`-absent skip fallback in `tools/build_skia.bat` so an older `/MT` prebuilt `skia.lib` is replaced with the `/MD`/`/MDd` source build instead of being skipped.

## 0.8.0 - unreleased
- c121: Convert **Usage Metrics** from a popup dialog into a permanent tab in `DependencyDoctorPanel` (`creator/DependencyDoctorPanel.h`, `creator/DependencyDoctorPanel.cpp`) with full CPU details (brand, vendor, arch, base MHz, L1/L2/L3 cache, TjMax), live WMI temperature reading, color-coded usage bars (Green `0–55%`, Orange `56–80%`, Red `>80%`), and a selectable **Auto-Throttle by Temp** algorithm with editable threshold (defaulting to a 20% safety margin below TjMax) that steps down active build threads down to 1 single core/thread.

## 0.7.18 - unreleased
- c120: Throttle `tools/git-sync-deps` in `tools/download_skia.bat` to 2 concurrent workers with exponential backoff retries to prevent `googlesource.com` HTTP 429 rate-limit failures.

## 0.7.17 - unreleased
- c119: Change `libs` in `libraries/ceres.json` from `ceres.lib` to `*.lib` so bundled `absl*.lib` static libraries are linked alongside `ceres.lib`.

## 0.7.16 - unreleased
- c118: Switch `skia` (`tools/download_skia.bat`, `tools/build_skia.bat`, `libraries/skia.json`) from `/MT` prebuilts to building `aseprite/skia` (`aseprite-m124`) from source via `gn` + `ninja` with `/MD` (Release) and `/MDd` (Debug) for both `x64` and `x86`.

## 0.7.15 - unreleased
- c117: Add `ntdll.lib` to `libraries/llvm.json` (`RtlGetLastNtStatus`), build `yaml-cpp` with `/MD`/`/MDd` (`-DYAML_MSVC_SHARED_RT=ON`) in `tools/build_yaml_cpp.bat`, and define `YAML_CPP_STATIC_DEFINE` / `CERES_STATIC_DEFINE` in showcase headers to match static `.lib` linkage.

## 0.7.14 - unreleased
- c116: Qualify `showcase::whisperSystemInfo`/`showcase::whisperTranscribePcm` in `AiMlShowcasePanel.h`, and isolate OpenCASCADE headers into `skeleton/src/OcctHelper.cpp` + `OcctHelper.h` so `Standard_Real.hxx`'s `Log` and `Handle(...)` macro do not collide with `namespace Log` or `CGAL::Handle`.

## 0.7.13 - unreleased
- c115: Fix 4 skeleton/build issues: isolate `whisper.h` into `skeleton/src/WhisperHelper.cpp` + `WhisperHelper.h` (preventing `ggml.h` redefinition with `llama.h` in `AiMlShowcasePanel.h`), update `rocksdb::DB::Open` to `std::unique_ptr<rocksdb::DB>` in `DataDbShowcasePanel.h`, replace removed `ts_parser_timeout_micros` with `TREE_SITTER_MIN_COMPATIBLE_LANGUAGE_VERSION` in `SystemsPerfShowcasePanel.h`, and ensure `tools/build_ceres.bat` copies generated `ceres/internal/export.h` from `_build/include` and `_build/config`.

## 0.7.12 - unreleased
- c114: Fix `libyara.vcxproj` patching in `tools/build_yara.bat` by using a temporary `.ps1` script (avoiding `cmd.exe` inline quoting issues) and verifying `cuckoo.c` removal before MSBuild.

## 0.7.11 - unreleased
- c113: Patch `libyara.vcxproj` in `tools/build_yara.bat` to disable the `cuckoo` (`jansson`) module and remove `jansson.lib`/`libcrypto.lib` from static `Lib` dependencies (fixing `jansson.h` not found), and pass `/MDd` for Debug builds.

## 0.7.10 - unreleased
- c112: Disable `llama-app`/`common` (`-DLLAMA_BUILD_APP=OFF -DLLAMA_BUILD_COMMON=OFF`), build only `--target llama`, and add recursive `dir /s /b` fallback for `.lib`/`.dll` collection in `tools/build_llama_cpp.bat`.

## 0.7.9 - unreleased
- c111: Detect OpenSSL headers (`VC_OPENSSL` / `<LibsRoot>\openssl`) and pass `/I` via `_CL_` in `tools/build_yara.bat` (fixing `openssl/crypto.h` not found in `libyara/crypto.h`), and replace `for /r "!SRC_DIR!\windows"` with `dir /s /b`.

## 0.7.8 - unreleased
- c110: Zero-pad thread labels in **Usage Metrics** (`creator/DependencyDoctorPanel.cpp`) to uniform digit width (`T1..T9`, `T01..T99`, `T001..T100+`).

## 0.7.7 - unreleased
- c109: Count already-built configs and existing `.obj`/`.o` files in `_build` during **Pre-Build Analysis** (`creator/DependencyDoctorPanel.cpp`) to display accurate remaining compiler tasks; and make `tools/build_ceres.bat` incremental (skips already-built configs and reuses valid `CMakeCache.txt` so MSBuild skips existing `.obj` files).

## 0.7.6 - unreleased
- c108: Pass `-DCMAKE_DEBUG_POSTFIX=d` when building `abseil` inside `tools/build_ceres.bat` so Debug `absl*d.lib`s do not overwrite Release `absl*.lib`s in `_stage` (`LNK2038` `MDd_DynamicDebug` vs `MD_DynamicRelease`).

## 0.7.5 - unreleased
- c107: Move the progress bar and Elapsed/ETA label inline into the `Doctor Terminal / Log` header row (between the title and `Track Last`); add an interactive **Pre-Build Analysis** dialog showing live scan progress, elapsed time, compilable file count & MB size, and estimated compiler tasks (`files × missing configs`) with **Proceed** / **Cancel**; and increment progress live per compiled `.c/.cc/.cpp/.cxx` file in `runCommandStreaming` (`creator/DependencyDoctorPanel.cpp`).

## 0.7.4 - unreleased
- c106: Pass `-DEIGEN_BUILD_BLAS=OFF -DEIGEN_BUILD_LAPACK=OFF` when staging `Eigen3Config.cmake` and fix `ceres*.lib` / `*.dll` lookup (`!BDIR!\lib\%%C\`, `!BDIR!\bin\%%C\`) using `dir /s /b` in `tools/build_ceres.bat`.

## 0.7.3 - unreleased
- c105: Include `<wx/wrapsizer.h>` in `creator/DependencyDoctorPanel.cpp` to fix `wxWrapSizer` undeclared identifier error on MSVC.

## 0.7.2 - unreleased
- c104: Stage `Eigen3Config.cmake` from `eigen` in `tools/build_ceres.bat` (auto-cloning `eigen` if missing) and pass `-DEigen3_DIR` so Ceres 2.3+ `find_package(Eigen3 3.4.0)` succeeds; upgrade **Usage Metrics** (`creator/DependencyDoctorPanel.h/.cpp`) with per-thread live CPU usage (`NtQuerySystemInformation`) and live Windows Job Object thread/core affinity control (`JOB_OBJECT_LIMIT_AFFINITY`, per-thread checkboxes, and **Reserve 1/2 Cores Free** buttons).

## 0.7.1 - unreleased
- c103: Fix MSVC `error C2445` ambiguous ternary expression (`const char[7]` vs `wxString`) in `DependencyDoctorPanel::openUsageMetricsWindow` (`creator/DependencyDoctorPanel.cpp`).

## 0.7.0 - unreleased
- c102: Fix MSVC CPU % scaling in `tools/toolchain.bat` using `/p:UseMultiToolTask=true /p:EnforceProcessCountAcrossBuilds=true /p:CL_MPCount=!WXAC_BUILD_JOBS!`; add a live **Usage Metrics** window (`GetLogicalProcessorInformationEx` + `GetSystemTimes` real-time CPU %, build allocation, and 1-free-core headroom) after **Abort** in `DependencyDoctorPanel`; add pre-analysis + progress bar + Elapsed/ETA between the terminal header and log box; and make the **Dependency Doctor** tab always open at startup and non-closable (no `X` button) in `creator/WizardFrame.cpp`.

## 0.6.15 - unreleased
- c101: Add a **CPU Limit** selector (`100%`, `75%`, `50%` default, `25%`, `1 Core`) in `DependencyDoctorPanel` (`creator/DependencyDoctorPanel.h/.cpp`) that exports `WXAC_BUILD_JOBS` / `CMAKE_BUILD_PARALLEL_LEVEL`, runs `<100%` builds at `BELOW_NORMAL_PRIORITY_CLASS`, and caps parallel jobs (`!WXAC_CMAKE_PAR!` + `/p:CL_MPCount=1`) in `tools/toolchain.bat` and all 47 CMake `tools/build_*.bat` scripts to prevent overheating.

## 0.6.14 - unreleased
- c100: Fix `BUILD_LIBRARY_TYPE` cache check in `tools/build_opencascade.bat` to only clean `BDIR` when the opposite type (`=Shared` vs `=Static`) is present in `CMakeCache.txt`, avoiding false cache wipes when CMake records `:UNINITIALIZED=` instead of `:STRING=`.

## 0.6.13 - unreleased
- c99: Replace `for /r "!SDIR!"` / `for /r "!BDIR!"` (which does not expand delayed `!VAR!` in `cmd.exe`) with `for /f "delims=" %%F in ('dir /s /b "!SDIR!\*.lib" 2^>nul')` in `tools/build_opencascade.bat`.

## 0.6.12 - unreleased
- c98: Fix chained `if ... if ... (...) else (...)` in `tools/build_opencascade.bat` (which caused `cmd.exe` to skip the `else` build block when `_NEED_REL=1`) by using a `_SKIP_KIND` flag.

## 0.6.11 - unreleased
- c97: Fix `tools/build_opencascade.bat` to copy `.lib`/`.dll` recursively from the CMake install stage (handling OCCT's `win64\vc*\lib` and `bin` layout) and headers from `inc\` / `include\`, failing fast if no `.lib` is produced.

## 0.6.10 - unreleased
- c96: Make `tools/build_opencascade.bat` incremental (tracks `.wxac_src_rev`, skips already-built `(Arch, Config, Kind)` targets when sources are unchanged unless `--force` is passed, auto-cleans stale `BUILD_LIBRARY_TYPE` caches, reuses valid CMake caches, and collects `.lib`/`.dll` from `win64` fallback), and add **Build Missing / Resume** vs **Force Rebuild (Clean)** in `DependencyDoctorPanel` (`creator/DependencyDoctorPanel.cpp`) so batch builds only build missing/partial libraries.

## 0.6.9 - unreleased
- c95: Auto-clone `abseil-cpp` in `tools/build_ceres.bat` if `<PreBuilds>\abseil` is not yet present so `Build / Rebuild` works without re-running `download_ceres.bat` first.

## 0.6.8 - unreleased
- c94: Auto-detect the installed Visual Studio `PlatformToolset` (`v145` / `v143` / `v142`) and pass `/p:PlatformToolset=...`, `/p:TrackFileAccess=false`, and `_CL_=/Z7` (Debug) in `tools/build_yara.bat` so `yara.sln` builds on VS 2022/2026 without requiring VS 2019 (`v142`).

## 0.6.7 - unreleased
- c93: Set `CMAKE_C_STANDARD=11` in `tools/build_treesitter.bat` (`_cmake_wrap/CMakeLists.txt`) plus `TrackFileAccess=false` and `_CL_=/Z7` (Debug) so MSVC compiles C11 `_Static_assert` in `tree_cursor.c`.

## 0.6.6 - unreleased
- c92: Pass `-DFAIL_ON_WARNINGS=OFF`, `TrackFileAccess=false`, and `_CL_=/Z7` (Debug) in `tools/build_rocksdb.bat` so MSVC `C4723` warnings in `ribbon_impl.h` are not treated as errors (`/WX`).

## 0.6.5 - unreleased
- c91: Pass `-DLLAMA_BUILD_TOOLS=OFF`, `TrackFileAccess=false`, and `_CL_=/Z7` (Debug) in `tools/build_llama_cpp.bat` so `llama-app` (`server-common.h` missing when `LLAMA_BUILD_SERVER=OFF`) and CLI tools are skipped.

## 0.6.4 - unreleased
- c90: Ensure `abseil-cpp` is cloned in `tools/download_ceres.bat` and built/staged per `x64`/`x86` × `lib`/`dll` (`-Dabsl_DIR`, `TrackFileAccess=false`, `/Z7`) in `tools/build_ceres.bat` so Ceres Solver 2.3+ configures and links cleanly.

## 0.6.3 - unreleased
- c89: Pass `-DBUILD_LIBRARY_TYPE=Static` / `Shared` and `/INCREMENTAL:NO` in `tools/build_opencascade.bat` so `x64 / lib` builds true static `.lib` archives instead of DLLs (avoiding `CVT1103` / `LNK1123` COFF conversion errors).

## 0.6.2 - unreleased
- c88: Pass `-DUSE_FREETYPE=OFF -DUSE_TK=OFF -DUSE_TCL=OFF` (unused with `BUILD_MODULE_Visualization=OFF` and `BUILD_MODULE_Draw=OFF`), `TrackFileAccess=false`, and `_CL_=/Z7` (Debug) in `tools/build_opencascade.bat` to fix the missing `3RDPARTY_FREETYPE_INCLUDE_DIR_*` CMake configure error.

## 0.6.1 - unreleased
- c87: Add `Select All` / `Deselect All` actions for Download, Build, and both to the `DependencyDoctorPanel` right-click context menu (`creator/DependencyDoctorPanel.cpp`).

## 0.6.0 - unreleased
- c86: Add KissFFT (`VC_KISSFFT`, `APP_WITH_KISSFFT`) library/module/download/build scripts (`x64`/`x86` × `lib`/`dll` + MinGW/Clang) and interactive spectrum demo in `skeleton/include/MathShowcasePanel.h`; upgrade `whisper_cpp` (`download_whisper_cpp.bat`, `build_whisper_cpp.bat`, `libraries/whisper_cpp.json`, `Generator.cpp`) for `x86` (`Win32`), `ggml-tiny.en.bin` model download/copy, `TrackFileAccess=false`, `/Z7`, and an interactive WAV Speech-to-Text demo in `skeleton/include/AiMlShowcasePanel.h`; and upgrade Dependency Doctor (`creator/DependencyDoctorPanel.cpp` and `tools/check_cpp_libs_env.bat`) to verify at least one `.lib`/`.dll` exists in each `x64` and `x86` (`Release`/`Debug`, `lib`/`dll`) folder with a clear heuristic disclaimer.

## 0.5.1 - unreleased
- c85: Fix `wxImage::ClearAlpha()` compile error in `OcrShowcasePanel::preprocessImage` (`skeleton/include/OpenCvShowcasePanel.h`) by copying `src` before calling `ClearAlpha()` in-place.

## 0.5.0 - unreleased
- c84: Add Tesseract OCR (`VC_TESSERACT`, `APP_WITH_TESSERACT`) library and module support (`libraries/tesseract.json`, `modules/tesseract/module.json`, `tools/download_tesseract.bat`, `tools/build_tesseract.bat` building Leptonica + Tesseract + `eng.traineddata`), register it in Dependency Doctor / bundling / `Generator.cpp`, and add an interactive **OCR (Tesseract + OpenCV)** demo in `skeleton/include/OpenCvShowcasePanel.h` supporting image browsing across all formats, OpenCV preprocessing, PSM/language selection, word bounding-box overlay, and UTF-8 text extraction.

## 0.4.3 - unreleased
- c83: Restore the top-right Legend box, Pin HUD background boxes, and Scale / `[AUTOROTATE ON]` footer status in `Math3DCanvas::paintWithOpenCv` (`skeleton/include/MathShowcasePanel.h`), and increase maximum 3D zoom 5x in both `MathShowcasePanel.h` (10x → 50x global, 8x → 40x per-axis) and `OpenCvShowcasePanel.h` (3.5x → 20x).

## 0.4.2 - unreleased
- c82: Switch `_CL_=/FS` to `_CL_=/Z7` in `tools/build_opencv.bat` so MSVC embeds Debug symbols into `.obj` files instead of writing shared `.pdb` files through `mspdbsrv.exe`, eliminating `error C2471` during parallel builds.

## 0.4.1 - unreleased
- c81: Set `_CL_=/FS` in `tools/build_opencv.bat` MSVC environment to force synchronous PDB writes (`mspdbsrv.exe`) and prevent `error C2471: cannot update program database` during parallel Debug builds.

## 0.4.0 - unreleased
- c80: Add an **Abort** button to `DependencyDoctorPanel` (`creator/DependencyDoctorPanel.h/.cpp`) that sets `cancelRequested_` and terminates the active Windows Job Object (`TerminateJobObject`), immediately stopping `cmd.exe` and any descendant `git` / `cmake` / `msbuild` / `cl` child processes during downloads, builds, or version checks.

## 0.3.1 - unreleased
- c79: Set `TrackFileAccess=false` in the MSVC environment of `tools/build_opencv.bat` so MSBuild `FileTracker` (`FTK1005: The media is write protected`) is also disabled during CMake `try_compile` configure checks, allowing `x64 / dll` and `x86` (`Win32`) to configure and build cleanly.

## 0.3.0 - unreleased
- c78: Remove hardcoded personal `K:\Data\CppLibs` fallback from `creator/DependencyDoctorPanel.cpp`; add selectable **PreBuilds Root** folder picker in Dependency Doctor (defaults to `<Libs Root>\preBuilds` if empty); persist `libs_root` / `prebuilds_root` in `wxAppCreator.cfg` and `libsRoot` / `prebuildsRoot` in project JSON (`engine/include/Generator.h`, `engine/src/ProjectConfigJson.cpp`, `creator/WizardFrame.cpp`); and honor `PREBUILDS_ROOT` in `tools/toolchain.bat` and all 69 `tools/download_*.bat` scripts.

## 0.2.6 - unreleased
- c77: Pass `-DBUILD_WITH_STATIC_CRT=OFF` in `tools/build_opencv.bat` so static OpenCV `.lib`s build with `/MD` (`/MDd`) instead of `/MT` (`LNK2038` `MT_StaticRelease` vs `MD_DynamicRelease`), and emit `/FORCE:MULTIPLE` for static (`lib`) builds in `engine/src/Generator.cpp` when both `sqlite3mc` and `libsodium` are enabled (`chacha20`/`poly1305` `LNK2005`).

## 0.2.5 - unreleased
- c76: Fix `MathShowcasePanel.h` OpenCV 5.x compile error (`'boundingRect': is not a member of 'cv'`) by computing the quad ROI bounds directly with `(std::min)`/`(std::max)` instead of `cv::boundingRect`.

## 0.2.4 - unreleased
- c75: Fix PowerShell `DataGridViewColumn[]` cast error in `installer/libs_env_wizard.ps1` by adding columns individually via `$dgv.Columns.Add($col)` instead of `AddRange(@(...))`.

## 0.2.3 - unreleased
- c74: Fix Inno Setup `VersionInfoVersion` error in `installer/build_installer.bat` by adding `+` to `delims=.-+` when splitting `VERSION` (`MAJOR.MINOR.PATCH+COMMIT_COUNT`) into `VMAJ.VMIN.VPAT.COMMIT`.

## 0.2.2 - unreleased
- c73: Fix `tools/build_opencv.bat` MSVC build and install copy: pass `/p:TrackFileAccess=false` to avoid MSBuild `FileTracker` (`FTK1005`) write-lock errors, recursively collect `*.lib` / `*.a` / `*.dll.a` and `*.dll` from `!SDIR!` (with fallback to `!BDIR!\lib\<Config>`, `!BDIR!\3rdparty\lib\<Config>`, and `!BDIR!\bin\<Config>`), and normalize `.a`/`.dll.a` outputs to `.lib` flatly inside `<out>\<arch>\<Config>\<kind>\` so Dependency Doctor and MSBuild find them.

## 0.2.1 - unreleased
- c72: Enable 32-bit (`x86` / `Win32`) OpenCV builds by removing `"x64Only": true` from `libraries/opencv.json` and updating `tools/build_opencv.bat` to build `x64 x86` for MSVC and clear `TC_ARCH_FILTER` for MinGW/Clang toolchains.

## 0.2.0 - unreleased
- c71: Add dedicated `OpenCV` demo tab (`skeleton/include/OpenCvShowcasePanel.h`) wired in `engine/src/Generator.cpp` when `APP_WITH_OPENCV` is enabled (2D primitives/geometry, interactive 3D Pyramid/Cube/Octahedron/Tetrahedron+Helix, 2D math graphs, and 3D surfaces rendered into `cv::Mat` with wireframe, Canny edge overlay, and auto-rotate), and add a conditional `Render: wxWidgets (Native) / OpenCV (cv::Mat)` selector to `skeleton/include/MathShowcasePanel.h` (`Math3DCanvas` and `Fallback2DPlot`) when OpenCV is linked.

## 0.1.2 - unreleased
- c70: Fix `:FindCMake` in all 45 `tools/build_*.bat` scripts to prefer Kitware CMake (`%ProgramFiles%\CMake`, `%ProgramFiles(x86)%\CMake`) and Visual Studio CMake (`vswhere`) before `where cmake` (skipping Strawberry Perl's `Ninja`-defaulting `cmake.exe`), unset `CMAKE_GENERATOR` for MSVC builds, prompt when `_build` traces exist to either clean or keep & resume from where the build left off, and automatically remove incompatible `CMakeCache.txt` folders in both `tools/build_*.bat` and `tools/toolchain.bat`.

## 0.1.1 - unreleased
- c69: Remove hardcoded `"My App"` / `"MyApp"` defaults in `creator/WizardFrame.cpp` so project identity fields start empty with placeholder hints, and validate required fields on Save JSON / Dry Run / Generate (jumping to the Identity page, focusing the first invalid field, highlighting empty/invalid boxes in red with a `"Cannot be empty"` hint, and showing a red error banner that clears as the user types).

## 0.1.0 - unreleased
- c142: Pin fmt to `12.1.0` in `tools/download_fmt.bat`, spdlog to `v1.17.0` (bundles fmt 12.1.0) in `tools/download_spdlog.bat`, and OpenXLSX-NX's bundled `third_party/fmt` to `12.1.0` in `tools/download_openxlsx.bat`, because fmt 12.2.x does not compile for 32-bit MinGW (GCC and Clang); note the pins in `docs/COMPILERS.md`.
- c141: Pass `CMAKE_C_COMPILER_TARGET` / `CMAKE_CXX_COMPILER_TARGET` (the target triple) in `tools/toolchain.bat` for Clang cross builds (arm64 on an x64 PC), so projects that detect the architecture from it when cross-compiling (zlib-ng inside OpenXLSX) no longer pick the x86 code for arm64.
- c140: Add a toolchain choice to the Dependency Doctor (`creator/DependencyDoctorPanel.cpp/.h`): MSVC (default), UCRT64, MINGW32, CLANG64, CLANGARM64 and llvm-mingw radio buttons, enabled only when `toolchains.ini` (written by `tools/check_compilers.bat`) reports them found and runnable, otherwise greyed with the tooltip "not installed - see Check compilers"; a "Check compilers" button runs `check_compilers.bat`, re-reads the result and shows the table with the install hints as selectable, copyable text; download/build scripts get `--toolchain <id>` (MSVC commands unchanged), scanning uses `<libs root>_<toolchain>` and `*.a` (without the MSVC `VC_*` env vars), and the choice is saved as `deps_toolchain=` in `wxAppCreator.cfg` via the new `onToolchainChanged` callback (`creator/WizardFrame.cpp/.h`).
- c139: Convert the remaining `tools/build_*.bat` to `--toolchain`: the CMake libraries (abseil, asmjit, assimp, blend2d, ceres, flatbuffers, grpc, hdf5 + HighFive, imgui, ixwebsocket, jolt, llama_cpp, llvm (static only), lmdb, mimalloc, nlopt, nng, onetbb, opencascade, opencv, protobuf, rocksdb, sdl3, treesitter, whisper_cpp, yaml_cpp, zeromq + cppzmq) build through `tools/toolchain.bat` with their MSVC CMake options (x64-only MSVC libraries: x64/arm64 only); header-only libraries copy their headers into `<lib_dependencies>_<toolchain>` without needing the compiler; duckdb, ffmpeg, onnxruntime, skia, wasmtime (prebuilt MSVC binaries), yara (MSBuild) and paho_mqtt print `[INFO] ... not available for <toolchain>` and exit 0. `bundle_lib_dependencies.bat` and `check_cpp_libs_env.bat` accept `--toolchain` (work on `<root>_<toolchain>`, look for `*.a`, no `VC_*` sources or env-var proposals). Document per-library support, the helper scripts and the missing generator support for `*.a` libraries in `docs/COMPILERS.md`.
- c138: Accept `--toolchain <msvc|ucrt64|mingw32|clang64|clangarm64|llvm-mingw>` in all `tools/download_*.bat` (sources stay toolchain-independent) and build the TestBench set with the MinGW/Clang toolchains through `tools/toolchain.bat`: `build_zlib` (renamed to `libz.a` / `libz.dll.a`), `fmt`, `freetype`, `libjpeg`, `libpng` and `minizip` (against the toolchain zlib), `zstd`, `libcurl` (Schannel), `pugixml`, `spdlog`, `yyjson`, `capstone`, `muparser`, `nanomodbus`, `libxls`, `openxlsx` (plus its bundled sub-libraries via the new `TC_COLLECT_BUILD`) and `bit7z` (static; reuses the MSVC `7za.dll`); without `--toolchain` the MSVC path is unchanged. `toolchain.bat` gains `TC_NO_COMPILER` for header-only scripts. `setup_extra_libs.bat` passes `--toolchain` through and no longer forwards `--heavy` as the destination folder. Fix the unescaped `(...)` in the "Cloning helper" echo lines of `download_blend2d/hdf5/mlpack/paho_mqtt/zeromq.bat`, which closed the `if` block early.
- c137: Add `tools/toolchain.bat`, the shared toolchain helper for `build_*.bat`: `:init` parses `--toolchain <msvc|ucrt64|mingw32|clang64|clangarm64|llvm-mingw>` / `WXAC_TOOLCHAIN` (default `msvc`, which changes nothing), and for the other toolchains switches `DEPS_ROOT` to `<lib_dependencies>_<toolchain>` (sources stay shared in `preBuilds`), reads `toolchains.ini` (running `check_compilers.bat -q` when missing or stale), fails with the install hint when the toolchain is missing, and prefixes `PATH`; `:cmake_build` runs one Ninja build per arch/config/kind with the toolchain compilers (`CMAKE_SYSTEM_NAME/PROCESSOR` only for arm64 cross builds), copies `*.a` / `*.dll.a` + `*.dll` into the usual `<lib>\<arch>\<config>\<lib|dll>` layout and the toolchain runtime DLLs into the `dll` folders; document it in `docs/COMPILERS.md`.
- c136: Add `tools/check_compilers.bat` (detects MSVC via `vswhere`, clang-cl as info only, MSYS2 UCRT64/MINGW32/CLANG64/CLANGARM64 with their gcc/clang, cmake and ninja, llvm-mingw with its i686/x86_64/aarch64 targets, CMake and Ninja; prints a found/missing table with verified WinGet ids, download pages and per-environment `pacman` commands; writes `%LOCALAPPDATA%\wxAppCreator\toolchains.ini`, `-q` quiet, `-o <file>`) and `docs/COMPILERS.md` (toolchain options, C++ ABI no-mixing rule with one `lib_dependencies_<toolchain>` set per toolchain, licences, installs, version pinning), linked from `README.md`.
- c83: Add multi-graph 3D overlay, per-surface color picking, and Select All / Deselect All controls to `Math3DCanvas` & `MathShowcasePanel` (`skeleton/include/MathShowcasePanel.h`): add `Plot / Replace 3D`, `+ Add Draw`, `Clear`, `wxColourPickerCtrl` (for next draw) and `Color...` (`wxColourDialog` for any printed graph with valley-to-peak shading), `Printed 3D Graphs` `wxCheckListBox` with `Select All` / `Deselect All` / `Remove` buttons, unified back-to-front quad depth sorting across all visible layers, and a color-coded 3D HUD legend.
- c82: Fix inverted mouse-drag rotation axes in `Math3DCanvas` (`skeleton/include/MathShowcasePanel.h`): subtract `d.x` / `d.y` from `yawDeg_` and `pitchDeg_` (`-=` instead of `+=`) so dragging left/right/up/down rotates the front of the 3D plot in the direction the mouse is pulled.
- c81: Fix `LNK2038` `RuntimeLibrary`/`_ITERATOR_DEBUG_LEVEL` mismatch in `Debug` (and wrong arch on `x86`) builds using `bit7z`: replace hardcoded `"libDir": "x64/Release/lib"` in `libraries/bit7z.json` with `"libDir": "lib/$(Platform)/$(Configuration)"` so MSBuild resolves `$(DepRoot_bit7z)\$(ArchShort)\$(DepConfig)\$(LinkKind)` per platform and configuration.
- c80: Fix delayed-expansion `for /r` path discovery bugs in `tools/build_bit7z.bat` (`BUILT_7ZA` and `PICKED_LIB` now use `for /f ... ('dir /s /b ...')` and also check `preBuilds\bit7z\lib\<arch>\<Config>\*.lib` directly).
- c79: Add `.7z` compression, extraction, AES-256 encryption/decryption, and header-encryption support via `bit7z` (`rikyoz/bit7z`, MPL-2.0 static `.lib` + `oleaut32.lib`) and official `7-Zip` (`ip7z/7zip` `CPP/7zip/Bundles/Format7z` -> `7za.dll`, LGPL-2.1+ without unRAR): add `tools/download_bit7z.bat` and `tools/build_bit7z.bat` (x64/x86 Release/Debug `bit7z.lib` + `nmake` `7za.dll`); add `VC_BIT7Z` auditing to `tools/check_cpp_libs_env.bat`, plus `bit7z` entries in `tools/setup_extra_libs.bat` and `tools/bundle_lib_dependencies.bat`; add `libraries/bit7z.json` and `modules/bit7z/module.json` (`APP_WITH_BIT7Z`), unconditional `7za.dll` deployment in `Directory.Build.targets` for both static and dynamic builds, and `bit7z` showcase/upgrade wiring in `engine/src/Generator.cpp`; and add interactive `7z AES-256 Roundtrip` (with encrypted headers & wrong-password rejection) and `Open / Extract .7z...` controls in `skeleton/include/ArchivesFormatsShowcasePanel.h`.
- c78: Fix UI freeze under high-frequency `Live Trend` streams + live `FFT Spectrum` modal (`wxGraph` + `skeleton/include/LiveTrendShowcasePanel.h`): add Reactor Control-style per-pixel column `(first, min, max, last)` decimation and `std::lower_bound` visible-window jump to `wxGraph/src/TrendChart.cpp`, coalesce same-timestamp batch samples in `TrendChart::addSamples`, eliminate full-history $O(N)$ Y-range scans and checked-iterator loops in `wxGraph/src/PlotCanvas.cpp` (plus stride decimation for dense scatter points), optimize `computeFFT` in `wxGraph/src/GraphAnalysis.cpp` from full-copy + 8,192 binary searches to zero-copy monotonic linear sweep, add `inRecompute_` + close-time `timer_.Stop()` guards in `wxGraph/src/GraphFftDialog.cpp`, add `DataCollector::setMaxPoints(size_t)` rolling buffer trimming, and update `LiveTrendShowcasePanel.h` to batch `addValues` once per channel per tick (250k-pt rolling cap) with `inTick_` re-entrancy protection and TrendChart envelope batching.
- c77: Silence MSVC third-party `fmt` v12 header/template warnings (`C4390` empty controlled statement in `format-inl.h`, `C4804` bool comparison in `format.h`) locally around `<fmt/core.h>` / `<spdlog/...>` includes and instantiations in `skeleton/include/ArchivesFormatsShowcasePanel.h`.
- c76: Emit an `extern "C" jpeg_std_huff_table` ITU-T.81 Annex K implementation in generated `include/ModuleShowcaseTabs.h` (`engine/src/Generator.cpp`) for static MSVC builds using `APP_WITH_LIBJPEG` (`!defined(WXUSINGDLL)`), resolving the final `wxtiff[d].lib(tif_jpeg.obj)` `LNK2019` symbol when `wxjpeg[d].lib` is ignored in favor of `libjpeg-turbo`'s `jpeg.lib`.
- c75: Fix all 4 static/dynamic Windows linker errors when building generated apps with full module showcase: parse and resolve `systemLibs` from `libraries/*.json` (`engine/include/Catalog.h`, `engine/src/Catalog.cpp`, `engine/src/Resolver.cpp`), add missing `iphlpapi.lib` + `crypt32.lib`/`secur32.lib`/`ws2_32.lib`/`wldap32.lib`/`normaliz.lib` to both `libraries/libcurl.json` and `modules/libcurl/module.json`, switch `spdlog` to header-only (`SPDLOG_FMT_EXTERNAL` + `FMT_HEADER_ONLY` when `openxlsx` or `fmt` is active) in `engine/src/Generator.cpp` so `spdlog.lib(bundled_fmtlib_format.obj)` cannot collide (`LNK2005`) with `OpenXLSX.lib` or `MainWindow.obj`, ignore `wxjpeg.lib;wxjpegd.lib` via `IgnoreSpecificDefaultLibraries` when `libjpeg` (`VC_LIBJPEG`) is linked statically, and add `-DMZ_PPMD=OFF` to `tools/build_minizip.bat` so `minizip.lib` has no unresolved `Ppmd8_*` externals.
- c74: Fix two MSVC compile errors in showcase headers: replace undeclared `colName(c)` calls with `colLetter(c)` in `skeleton/include/ExcelShowcasePanel.h` (`onExportPdf` and `SheetPrintout::OnPrintPage`), and define `inline constexpr double kTwoPi = 2.0 * kPi;` in `skeleton/include/MathShowcasePanel.h` for `runPocketFftDemo()`.
- c73: Fix two unescaped `&` command-splitting bugs in `tools/check_cpp_libs_env.bat` (banner `& CppLibs` and `NOT FOUND` `& no folder`) and replace `for /r "!_DIR!"` (which failed to expand delayed `!_DIR!` in `cmd.exe`, causing false `libs:MISSING` on `wxWidgets`, `lua`, `openssl`, `podofo`, `libusb`, and `wxGraph`) with `dir /s /b "!_DIR!\*.lib"`, plus add recursive header/subdir fallback (fixing `podofo` & `libpng18` detection); pass `-DBUILD_STATIC_LIBS=!STATIC_FLAG!` + DLL existence guard in `tools/build_capstone.bat` so Capstone's `dll` pass builds `capstone.dll` instead of static-only `.lib`; and add `libpng18` include/header/DLL cleanup support in `engine/src/Generator.cpp`.
- c72: Add `tools/check_cpp_libs_env.bat` to audit Global (`HKLM\SYSTEM\CurrentControlSet\Control\Session Manager\Environment`) environment variables against `K:\Data\CppLibs` (ignoring User/HKCU vars), verify headers and x64/x86 Release/Debug `.lib` completeness for all 34 known libraries plus any extra folders mapped to `VC_<UPPERCASE_NAME>`, and interactively propose/set missing or stale Global variables (`setx ... /M`).
- c71: Add Plot & Excel PDF export + native Print (`wxGraph` `PlotCanvas::exportPDF` / `printPlot`, `GraphViewPanel` `Export PDF...` & `Print...` toolbar + menu actions, `ExcelShowcasePanel.h` multi-page vector PDF table export + `wxPrinter` sheet printout); upgrade `Boost / Net` showcase into multi-tab `skeleton/include/BoostShowcasePanel.h` (TCP/IP Echo Server+Client, RFC-5321 SMTP Email Sender + local mock server, HTTP Server+GET Client, Boost.Multiprecision/UUID/CRC/BGL Dijkstra); add 16 static+dynamic/header-only libraries (`zstd`, `minizip`, `libpng`, `libjpeg`, `stb`, `nlohmann_json`, `yyjson`, `pugixml`, `capstone`, `pocketfft`, `spectra`, `glm`, `nanomodbus`, `libcurl`, `fmt`, `spdlog`) + `zlib`/`freetype` modules with `tools/{download,build}_*.bat` + `tools/setup_extra_libs.bat`, `libraries/*.json`, `modules/*/module.json`, `bundle_lib_dependencies.bat`, `Generator.cpp` MSBuild & `UpgradeProject` sync, interactive showcase panels (`ArchivesFormatsShowcasePanel.h`, `ImagingShowcasePanel.h`, `DisasmProtocolsShowcasePanel.h`, plus `FFT/Sparse/GLM` tab in `MathShowcasePanel.h`), and fix `build_zlib.bat` to match modern `madler/zlib` `libzs*.lib`/`libz*.dll` outputs.
- c70: Add `tools/download_zlib.bat`, `tools/build_zlib.bat`, `tools/download_freetype.bat`, and `tools/build_freetype.bat` (cloning cleanly inside `lib_dependencies\preBuilds\` and building `x64`/`x86` × `Release`/`Debug` × `lib`/`dll` into `lib_dependencies\{zlib,freetype}\` with normalized static/import `zlib.lib` & `freetype.lib` names); update `tools/bundle_lib_dependencies.bat` `:Bundle_Optional` to recognize in-place `zlib`/`freetype` builds; and add `ZLIB_DLL`, `$(DepRoot_freetype)\include\freetype2` fallback include, and DLL cleanup/copy rules in `engine/src/Generator.cpp`.
- c69: Fix `Live Trend` legend toggling & scrolling and clarify Nyquist aliasing / dual charts: keep hidden series visible as hollow/muted legend chips in `wxGraph/src/TrendChart.cpp` so clicking toggles them back on cleanly plus add right-click `Show All Series`; wrap `LiveTrendShowcasePanel`'s parameter editor in a horizontal+vertical `wxScrolledWindow` and top controls in `wxWrapSizer`; add `fs` sampling rate + `ALIAS! f >= fs/2` warning pill + one-click `Auto dt` button (sets `dt = 1/(25 * maxFreq)` and real-time `Pts/tick`); and add a `Wall-Clock Strip` toggle + tooltips clarifying top wall-clock `TrendChart` (`-8m..now`) vs bottom simulation-time `GraphViewPanel`.
- c68: Fix `Visible Window: X = ...` label overlap/clipping against the `Use Cursors [X1..X2]` checkbox in `wxGraph/src/GraphViewPanel.cpp` (`updateStatistics()` now calls `InvalidateBestSize()`, updates `statsScopeLbl_` minimum width, and re-runs `statsPane_->Layout()`).
- c67: Fix `LiveTrendShowcasePanel.h` `WxGraph::DataCollector*` return type from `addSeries()`; add `VC_MUPARSER` (`beltoforion/muparser`, `ENABLE_WIDE_CHAR=ON`, static+dynamic x86/x64), `VC_EXPRTK` (`ArashPartow/exprtk`), and `VC_EIGEN` (`libeigen/eigen`) download/build `.bat` tools (`tools/{download,build}_{muparser,exprtk,eigen}.bat`), update `bundle_lib_dependencies.bat`, add `libraries/{muparser,exprtk,eigen}.json` & `modules/{muparser,exprtk,eigen}/module.json`, wire `MUPARSER_STATIC`/DLL handling + `MathShowcasePanel.h` sync in `Generator.cpp`, and implement the **`Math & 3D`** showcase tab (`skeleton/include/MathShowcasePanel.h`) featuring a pure-wx interactive 3D surface/vector/curve canvas (`Math3DCanvas`), multivariable & 1D calculus, RK4 Cauchy ODE solver, Maxwell divergence/rotor/Poynting flux, live 2D Navier-Stokes Chorin projection vorticity solver, Eigen matrix/eigenvalue/SVD & 2nd-order tensor invariants, and complex domain-colored `w = f(z)` plotting.
- c66: Make the `Live Trend` showcase tab fully interactive and configurable via `skeleton/include/LiveTrendShowcasePanel.h` (synced during `Generate` & `UpgradeProject`): per-channel enable toggle, 9 waveforms (`Sine`, `Cosine`, `Square / PWM`, `Triangle`, `Sawtooth`, `Two-Tone Harmonic`, `Damped Sine`, `Sine + Ripple`, `DC + Noise`), live Peak, Offset, Frequency (Hz), Duty (%), Phase (°), Harm/Decay, and Noise RMS parameters, collapsible generator bar, quick presets (including `FFT Multi-Harmonic` & `GUI Stress`), and configurable refresh timer (`5..5000 ms`), `dt` step, batch `Pts/tick`, plus live UI FPS / pts/s telemetry; and fix Windows CP1252 mojibake (`Î”f` -> `Δf`, middle dot) in `wxGraph/src/GraphFftDialog.cpp` and `wxGraph/src/PlotCanvas.cpp`.
- c65: Fix two UI/edit bugs in `skeleton/include/ExcelShowcasePanel.h`: replace native `wxBU_EXACTFIT` sheet buttons with a custom-drawn `ExcelSheetBar` pill strip whose pill widths are measured with bold text (so active bold labels like `"living details 2019"` never clip), and invalidate `wxGrid`'s attribute cache via `RefreshAttr(row, c)` before `ForceRefresh()` / `CanEnableCellControl()` in `beginEditCell` and `endEditRowAndRefresh` (fixing the `grid.cpp(7941) assert "CanEnableCellControl()" failed` debug alert on double-click / `F2` / right-click edit).
- c64: Fix MSVC compile errors in `skeleton/include/ExcelShowcasePanel.h`: explicitly include `XLMergeCells.hpp` (not pulled by `OpenXLSX.hpp`, fixing `C2027` incomplete type) and wrap `"READY"`, `"--"`, `"EMPTY"`, and `""` in `wxString(...)` inside ternary expressions (fixing `C2445`).
- c63: Accommodate `VC_OPENXLSX` (`openxlsx`) and `VC_LIBXLS` (`libxls`) across `wxAppCreator` and implement a cross-format **Excel** showcase tab: added `modules/openxlsx/module.json` (`APP_WITH_OPENXLSX`, `bcrypt.lib`) and `modules/libxls/module.json` (`APP_WITH_LIBXLS`), wired `$(DepRoot_openxlsx)\include\OpenXLSX` + `ModuleDemos.h` status + `UpgradeProject` sync in `Generator.cpp`, and created `skeleton/include/ExcelShowcasePanel.h` (sleek owner-drawn status/inspector ribbons, clickable sheet pills, virtual `wxGrid` opening `.xlsx`/`.xls` in view-only mode with `DB_Tools`-style double-click/`F2` row editing on `.xlsx`, right-click `Insert Function` `SUM`/`AVERAGE`/`MIN`/`MAX`/`COUNT`/custom formulas, precedent/dependent formula relation following, `.xls -> .xlsx` conversion, and CSV/XLSX export).
- c62: Add OpenXLSX (`twn39/OpenXLSX-NX`, BSD-3-Clause) and `libxls` (`libxls/libxls`, BSD-2-Clause) support: added `tools/download_openxlsx.bat`, `tools/download_libxls.bat` (cloning/updating strictly inside `lib_dependencies\preBuilds\`), `tools/build_openxlsx.bat`, and `tools/build_libxls.bat` (building `x64`/`x86` × `Release`/`Debug` × `lib`/`dll` into `lib_dependencies\<lib>\`, fixing `fast_float` header installation for OpenXLSX-NX and wrapping `libxls` C sources via an isolated `_cmake` CMake wrapper); updated `tools/bundle_lib_dependencies.bat` to include `OpenXLSX` and `libxls` and prompt before overwriting existing library folders across all libraries (`[y/N/a/s]`, `-y`); added `libraries/openxlsx.json` + `libraries/libxls.json`, `FMT_HEADER_ONLY`/`OPENXLSX_STATIC_DEFINE` + `_OpenXlsxDepLibs` linkage, DLL copy/cleanup, and alias discovery in `Generator.cpp` + `EngineSelfTest.cpp`.
- c61: Gate OpenSSL DLL copy on `LinkKind=='dll'` (since `dumpbin /dependents` confirmed `podofo.dll` and `My App.exe` do not import OpenSSL DLLs at runtime) and delete stale static-linked/unused DLLs (`sqlite3mc*.dll`, `serial.dll`, `lua.dll`, `libsodium.dll`, `wxGraph.dll`, `libcrypto-*.dll`, `libssl-*.dll`, `legacy.dll`) from `$(OutDir)` during `LinkKind=='lib'` builds so Static `Release` contains only `podofo.dll` + `libusb-1.0.dll`.
- c60: Fix Inno Setup Static install missing `podofo.dll`, `libusb-1.0.dll`, and OpenSSL runtime DLLs (`TemplateApp.iss` now packages `{#BuildsDir}\<x64|Win32>\Release\*.dll` with `skipifsourcedoesntexist` for `IsStatic` after cleaning stale DLLs), and gate `CopyResolvedDependencyDlls` in `Directory.Build.targets` by `LinkKind=='dll'` / `PodofoKind=='shared'` / `LibusbKind=='dll'` so Static `Release` builds carry only genuinely required dynamic/LGPL DLLs.
- c58: Fix `tools/bundle_lib_dependencies.bat` `cmd.exe` parse-time `%DST%`/`%_EV%` expansion bug (caused libraries to copy into the previous library's destination folder) by moving each library into isolated subroutines with delayed `!SRC!`/`!DST!`/`!%~1!` expansion and using `robocopy /S` to skip empty folders.
- c57: Fix MSVC `error C2445` ambiguous ternary between `const char [6]` and `wxString` in `creator/WizardFrame.cpp(99)`.
- c56: Remove all ZeroMQ (`zeromq` library/module, `APP_WITH_ZMQ`, MSBuild `_Zmq*` lookup/linking) and replace the showcase `ZeroMQ / Boost` tab with a `Boost / Net` showcase featuring a header-only `Boost.Asio` TCP loopback test; add single-folder `lib_dependencies` bundle auto-discovery (`ScanDependenciesRoot`, `FindBundledDependenciesRoot`, GUI `Browse & Scan...` / `Scan Folder` + startup `lib_dependencies\` auto-detect next to exe, CLI `--deps-root`, `VerifyLibrary`/`CheckEnvironment` `sharedRoot` lookup, and `Directory.Build.props` fallbacks for `WXWIN` / `VC_SQLITE` / `VC_WJWWOOD_SERIAL` so end users can build with zero env vars set); and add `tools/bundle_lib_dependencies.bat` to copy strictly needed headers, `.lib`, and `.dll` files into a compact `lib_dependencies` folder.
- c55: Fix `Release x64` ZeroMQ `fatal error C1047` (older `v143` `/GL` static `libzmq-v143-mt-s-*.lib` vs VS18 `v145` `/LTCG`) by falling back to toolset-agnostic ZeroMQ DLL import lib + DLL copy when static `.lib` toolset tag differs from `$(PlatformToolsetVersion)`; fix `Release Win32` / `Release_DLL Win32` ZeroMQ `LNK2001` (`_zmq_*`) by probing arch-specific subfolders first, detecting `x64`-only flat `lib\Release`/`Debug` layouts via `_zmq_ctx_new` export presence, and gating `APP_WITH_ZMQ` + warning cleanly when `Win32` `libzmq` is absent; and fix 4 `C4018` signed/unsigned warnings in `modules/graph2d`.
- c54: Implement `wxGraph` Step 5 (Derived/Math channels & FFT Spectrum analyzer): added `GraphAnalysis` (`A+B`, `A-B`, `A*B`, `A/B`, `k*A+b`, `|A|`, `dA/dX`, trapezoidal `Integral`, `Moving Average`, `Sliding RMS`, plus pure C++20 Cooley-Tukey Radix-2 `computeFFT` with Hann/Hamming/Blackman/Rectangular windows, DC removal, dB/Linear scale, peak frequency & THD%); added `GraphMathDialog` (`Math / Derived...` button with auto-recompute on live data) and `GraphFftDialog` (`FFT Spectrum...` interactive PlotCanvas analyzer with overlay mode, cursors/visible/full scope, live auto-update, peak reference marker, CSV & PNG/BMP/SVG export).
- c53: Implement `wxGraph` Step 4 + Reactor Control Shift-hover intersection bubbles: holding `Shift` (even without moving the mouse, via enter/leave poll timer) highlights hollow coloured bubbles directly where each crossed curve meets the vertical cursor line alongside the value box; added Auto-Scroll `Follow Latest` rolling time window (default on in `Live Trend`, toolbar button, context menu, and `View Settings...`); added per-axis `Lock axis range` and `Invert axis direction` across pan/zoom/box-zoom/cursors/ticks; and added vector `SVG` export (`PlotCanvas::exportSVG`, available in `Export Image...` as `.svg`).
- c52: Fix MSVC `error C2445` ambiguous ternary in `TrendChart.cpp(37)` (prevented `wxGraph` `build_all.bat` from compiling and syncing `VC_WXGRAPH`), and implement `wxGraph` Step 3: live visible-window & `[X1..X2]` cursor-window series statistics (`DataCollector::computeStats`, collapsible `Stats` panel in `GraphViewPanel` with `N`, `Min`, `Max`, `Peak-Peak`, `Mean`, `RMS`, `StdDev`, `Last` + `Copy Stats CSV`), horizontal/vertical reference lines & shaded threshold bands (`RefLine`, `ThresholdBand`, `GraphAnnotationsDialog`, right-click quick marker insertion, `.view` persistence), and `wxWrapSizer` responsive toolbar.
- c51: Auto-sync `wxGraph` headers & built `.lib`/`.dll` to `VC_WXGRAPH` in both `wxGraph/build_all.bat` and `wxGraph.vcxproj` PostBuildEvent (prevents stale headers/binaries like missing `updatePointCounts` when `VC_WXGRAPH` points to `K:\Data\CppLibs\wxGraph`), and use readable series legend names (`Voltage`, `Harmonic`, `Current`) in `TrendChart` samples.
- c50: Implement `wxGraph` Step 2 + UI fixes: majority-unit Left axis & middle-dot-stacked Right axis (`% · °C · mA · W`) placed cleanly in left/right margins; `SeriesListPanel` dynamic `All devices` dropdown sizing, locked uniform row heights, X-responsive `Device`/`Series` column expansion with minimums, and truncated-cell tooltips; Right-drag Box Zoom + zoom stack (`Undo Zoom` / `Z` / `Backspace`); draggable dual measurement cursors (`X1`/`X2`, `Y1`/`Y2`) with `ΔX`, `1/ΔX`, `ΔY`, `Slope` HUD; and `Live Trend` tab streaming live into both `TrendChart` and full `GraphViewPanel` with `Pause Live` / `Clear Data`.
- c49: Add Reactor Control-style separate `LogViewerFrame` window (opened via `Show Logs` button or `Ctrl+L`, removing inline `Logs` tab & `Settings -> Log Level`, with per-level colors, filter checkboxes, search + only matching lines, pause, detail pane, and context menu), fix `PlotCanvas` Left/Right Y-axis & X-axis unit labels, and implement `wxGraph` Step 1 (`GraphRangeDialog` View Settings + Save/Load view, combined multi-series CSV + PNG/BMP/Clipboard export, legend draw-mode cycling / 2x highlight, and `TrendChart` detach/dock button + hover crosshair + `Live Trend` showcase tab).
- c48: Fix `wxGraph` LNK2038/LNK1319 runtime mismatch in Debug/x86/DLL builds (`libraries/wxgraph.json` had hardcoded `Release/x64/static` emitted before `$(DepConfig)\$(ArchShort)\$(WxGraphKind)` in `Directory.Build.targets`), emit `Directory.Build.targets` during `Upgrade()`, copy `wxGraph.dll` only for shared `_DLL` builds, and add `EngineSelfTest` regression check.
- c47: Fix `MainWindow.cpp` `Log::Level` -> `LogLevel` compile error (populate all 7 `None..Trace` levels + `AppSettings::setInt`), initialize `GraphPanel` raw pointers and guard zero/invalid sizes to prevent 2D plot crashes, and wire real `WxGraph::GraphViewPanel` + `VC_WXGRAPH` check into `ModuleShowcase::PopulateTabs` and `ModuleDemos::BuildReport` so both `MyApp` and `libsDemo` run interactive `wxGraph`.
- c46: Fix `GraphPanel::OnHoverTimer` / `OnMouseLeave` null `_FromParentStatusBar` crash, suppress harmless `LNK4075`, upgrade `wxGraph` with full `AI_Claude_fork_Opus5.5` features (all 11 `SeriesListPanel` columns + inline editors + multi-row menu, `PlotCanvas` 8 glyphs + Shift-hover multi-series readout + axis NumberStyle/log/drag/wheel + 13-row shortcut help), and give `Logs` its own dedicated tab in `MainWindow`.
- c45: Add standalone `wxGraph` library (`wxGraph/wxGraph.sln`, `wxGraph.vcxproj`, `build_all.bat`, `CMakeLists.txt`, and `wxAppCreator.sln` entry) outputting `wxGraph/build/include/` and `build/<Debug|Release>/<x86|x64>/<static|shared>/`, plus `libraries/wxgraph.json` (`VC_WXGRAPH`), `modules/wxgraph/`, `WXGRAPH_USE_DLL`, `wxGraph.dll` copy, and interactive `wxGraph` tab in `ModuleShowcaseTabs.h`.
- c44: Define `LIBS_DEMO_STANDALONE` in `LibsDemoApp.cpp` so `libsDemo` skips `Theme::accent()` and `GraphPanel` (which live in `MyApp`'s `src/`) and links cleanly.
- c43: Add Reactor Control (`UiKit`) 8 tinted background tones (`Plain`, `Slate`, `Green`, `Orange`, `Pink`, `Bordeaux`, `Teal`, `Lavender`) propagated to all new windows, inline log-level selector + per-level log colours in `MainWindow`, and real `GraphPanel` (`graph2d`) in the `2D Plot` tab.
- c42: Add `iphlpapi.lib` to `zeromq` module (fixes `libsDemo` LNK2001), fix `MainWindow` `wxNotebook` root-panel layout (fixes collapsed "Seri" tab), replace accent buttons with `DB_Tools`-style circular `AccentPicker`, and pass explicit `-Top`/`-Bottom`/`-OutDir` to `make-icon.ps1`.
- c41: Move `#include "GeneratedDependencies.h"` to file scope in `skeleton/src/AboutDialog.cpp` (fixes C2870).
- c40: Apply `iconTop` / `iconBottom` to `art/make-icon.ps1` and silently regenerate `art/app.ico` + `art/app.png` on Windows during `Generate()`.
- c39: Add `DB_Tools`-style System/Light/Dark + 5-Accent `Theme` & `onTheme()` dialog, dynamic `About -> Dependencies` (`GeneratedDependencies.h`), and interactive `wxNotebook` tabs (`ModuleShowcaseTabs.h`) for both `MyApp` and `libsDemo`.
- c38: Add `modules/checksums/src/PlatformFs.cpp` implementing `Platform::flushFileToDisk` (fixes LNK2019 in `FileTools.cpp`).
- c37: Auto-resolve ZeroMQ `.lib` (`libzmq-*-mt-gd-*` / `-mt-sgd-*` / `-mt-*` / `-mt-s-*` + `ZMQ_STATIC`) and static PoDoFo `podofo_private.lib`/`podofo_3rdparty.lib`/`deps/*.lib` in `Directory.Build.targets`.
- c36: Fix MSB4011 duplicate `Directory.Build.props` import (split into auto-imported `Directory.Build.props` + `Directory.Build.targets`), fix `lua.lib` + `Builds\` layout (`LUA_BUILD_AS_DLL`, `SERIAL_USE_DLL`, `sqlite3.dll`/`lua.dll`/`serial.dll`/`openssl` DLL copies), and fix `winsock2.h` vs `winsock.h` include order in `src_demo/ModuleDemos.h`.
- c35: Support official `libusb` release layout (`VS2025\MS64\dll`, `VS2022\MS64\dll`, `MS32`, `static`) in `Directory.Build.props` (link dirs + DLL copy) and `VerifyLibrary()`.
- c34: Split into two projects: main app in `src/` is 100% strict & fail-fast (`StrictDependencies=true`, pure unguarded `PdfOut.cpp`/`LuaEngine.cpp`/`MainWindow.cpp`), plus optional companion `libsDemo` project in `src_demo/` (`StrictDependencies=false`, checkbox in Git/Installer/Demo page & JSON `includeDemoProject`).
- c33: Add zero-overhead compile-time `__has_include` + `#pragma message` guards for all third-party libraries (`ModuleDemos.h`, `PdfOut.cpp`, `LuaEngine.cpp`) and an MSBuild `CheckResolvedDependencies` pre-build warning target in `Directory.Build.props`.
- c32: Fix PoDoFo include/lib resolution (`ArchShort` instead of early-evaluated `$(PlatformShortName)`, explicit `Directory.Build.props` import after `ItemDefinitionGroup`s in `TemplateApp.vcxproj`, and `__has_include(<podofo/podofo.h>)` guard).
- c31: Consolidate multi-OS / multi-IDE project files under `projects/<win|lin|mac>/<vs|vscode|codeblocks|cmake>/` with `../../../` relative paths to the shared root source tree.
- c30: Fix JSON load/save round-trip (defer summary refresh until all UI controls load), fix module compile errors (sha512, EncryptedDatabase, ErrorReport, TrendChart, PoDoFo/Boost include/lib paths), and generate per-OS/per-IDE folders (windows/vs, linux/vscode, etc.) when multiple OSes are selected.
- c29: Enable horizontal + vertical scrolling (SetScrollRate(10, 10)) and minimum column widths on Dependencies page.
- c28: Fix winVS $(ProjectDir)..\include path, group module files into Header Files/Source Files in .vcxproj.filters, make all modules self-contained.
- c27: Split envvar_existing vs envvar_set, per-library Check button - c26: Clean Source Path override, copy binaries/sources with size/time estimate prompt, fix installer/deps// and duplicate LICENSE.md.
- c26: Clean Dependency Doctor table (remove misaligned Win32 VRULES/HRULES, auto-fit Path column).
- c25: Dependency Doctor falls back to Windows Registry (HKCU/HKLM Environment) to detect newly set env vars without restarting VS.
- c24: Modules Select All/Deselect All/Defaults + exclusive-group toggle + escaped - c23: Call, table Dependency Doctor, structured Preview/Modules output, BSL licence, libusb default dynamic.
- c23: Call wxInitAllImageHandlers() in CreatorApp::OnInit() so art/app.png loads in About.
- c22: Include wx/app.h in WizardFrame.cpp for wx 3.3 SetAppearance().
- c21: Add 5-tab CreatorAboutDialog (About, Developer, Dependencies, Changes, System + Copy to Clipboard) matching wxAppTemplate.
- c20: Call wxApp::SetAppearance() at startup (native wxWidgets 3.3+ dark mode) + prompt to restart when changing theme.
- c19: Persist theme - c18: Fix color tone (wxAppCreator.cfg), accent strip + tinted palette, Windows dark titlebar + full redraw, and View > Restart App Now.
- c18: Fix multi-size app.ico + SetIcon, add menu bar (File/View/Tools/Help) + live Theme in WizardFrame, fix VC_ZMQ libDir, add graph2d - c17: Fix trend_chart modules.
- c17: Fix podofo requires (bundled zlib/freetype), add zeromq/boost/libusb libs - c16: PoDoFo modules, and add conditional ModuleDemos menu to skeleton.
- c16: PoDoFo defaults to dynamic linking (DLL) with static non-commercialization warning; Link column on Dependencies page.
- c15: Fix vcxproj IntDir/PostBuildEvent (MSB8028/MSB3073), add WX/Creator multi-size icon (art/app.ico), and live System/Light/Dark theme in WizardFrame.
- c14: Fix wxAppCreator/CLI/EngineTests .vcxproj source lists and IntDir.
- c13: Root wxAppCreator.sln + wxAppCreator/CLI/EngineTests .vcxproj (plus skeleton/TemplateApp).
- c12: Fix invalid XML comment (-- in skeleton/TemplateApp.vcxproj).
- c11: Multi-OS (Windows/Linux/macOS) - c10: Dependency Multi-IDE (winVS/, winCB/, linCB/, macCB/, CMake, .vscode/, src/sources.txt) support.
- c10: Dependency Doctor (--doctor + GUI), CI workflow + .editorconfig generation, and 3 new modules (single_instance, crash_handler, recent_files).
- c9: UpgradeProject (wxappcreator.lock) in engine, CLI --upgrade, and GUI button.
- c8: 13 modules extracted into modules/ + vcxproj module-file registration.
- c7: Languages, Themes - c6: Dependencies Colors (live preview + ThemeDefaults.h), and License (compatibility check) pages.
- c6: Dependencies wizard page (mode, env var, User/Machine scope + admin warning, shared root) + tools/setup-env.ps1.
- c5: GUI wizard (WizardFrame: Identity, Builds, Modules, Git/Installer, Preview - c4: CLI Generate, Presets, JSON load/save).
- c4: CLI (wxappcreator-cli), ProjectConfig JSON serializer, and 3 presets.
- c3: engine/Generator (copy, rename, GUIDs, sln/vcxproj pruning, AppInfo, Directory.Build.props, notices, lock, fetch-deps, dry-run) + tests.
- c2: engine (Catalog, Licenses, Resolver), 10 library manifests, CMake + self-tests.
- c1: LICENSE.md (proprietary, Fation Coga); plan: licence page chooses type + holder.
- c0: repository created; skeleton copied from wxAppTemplate (template@dbed6f9); skeleton build
  number now = commit number (BuildCounter.txt removed, exe suffix `bN` -> `cN`); plan and module
  survey in docs/.
