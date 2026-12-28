# Compilers and toolchains for `lib_dependencies`

wxAppCreator builds its third-party libraries (`tools/build_*.bat`) with **MSVC by default**.
The same scripts can also build them with open-source toolchains, so the libraries are not tied
to a Visual Studio licence. This page explains the options, how to install them, and how to check
what is installed.

## 1. The options

| Toolchain id | What it is | C++ library | C runtime | Targets | Usable with MSVC-built C++ libs? | Licence situation |
|---|---|---|---|---|---|---|
| `msvc` (default) | Visual Studio / Build Tools `cl.exe` | MSVC STL | UCRT | x64, x86 (+ arm64 if the ARM64 component is installed) | yes (it *is* MSVC) | Visual Studio licence terms (Community: individuals, open source, education, and small teams within its limits; otherwise Professional/Enterprise). Build Tools need a valid Visual Studio licence for commercial closed-source work. |
| `clang-cl` (info only) | LLVM's MSVC-compatible driver | MSVC STL | UCRT | x64, x86, arm64 | yes (MSVC ABI) | The compiler is Apache-2.0, but it uses the MSVC headers, libraries and linker, so the **MSVC Build Tools licence still applies**. The checker only reports it; it is not offered as a separate toolchain. |
| `ucrt64` | MSYS2 UCRT64: GCC + binutils | libstdc++ | UCRT | x64 | **no** (C++ ABI differs) | GCC is GPLv3 **with the GCC Runtime Library Exception**: your own (closed-source) programs may be compiled and shipped freely. mingw-w64 headers/CRT: permissive; winpthreads: MIT. |
| `mingw32` | MSYS2 MINGW32: GCC + binutils, 32-bit | libstdc++ | MSVCRT (old CRT) | x86 | **no** | as `ucrt64`. MSYS2 lists MINGW32 as a *legacy* environment and is slowly dropping 32-bit packages (there is no MINGW32 CMake package - use Kitware CMake). |
| `clang64` | MSYS2 CLANG64: Clang + LLD | libc++ | UCRT | x64 | **no** | LLVM/Clang/libc++: Apache-2.0 WITH LLVM-exception (no attribution needed for compiled code). |
| `clangarm64` | MSYS2 CLANGARM64: Clang + LLD, native ARM64 | libc++ | UCRT | arm64 | **no** | as `clang64`. **Runs only on ARM64 Windows 11 hosts** (its compilers are ARM64 binaries). |
| `llvm-mingw` | Martin Storsjö's standalone Clang/LLD/libc++ MinGW toolchain (one zip, no installer) | libc++ | UCRT (recommended zip) or MSVCRT | x64, x86, arm64 (also armv7, arm64ec - not used here) from **any** host | **no** | as `clang64`. Cross-compiles ARM64 from an x64 PC. |

Why there is no `clang-cl` toolchain: clang-cl produces MSVC-compatible objects, but it needs the
MSVC headers, CRT/STL libraries and `link.exe` (or `lld-link` + the MSVC libraries) - i.e. the
Visual Studio Build Tools, with their licence. It brings no licence benefit over `msvc`.

## 2. The important rule: never mix C++ libraries from different toolchains

C++ libraries are only compatible with code built by the **same** toolchain family:

* MSVC (and clang-cl) use the MSVC C++ ABI and the MSVC STL.
* GCC (`ucrt64`, `mingw32`) uses the Itanium C++ ABI and **libstdc++**.
* Clang in MinGW mode (`clang64`, `clangarm64`, `llvm-mingw`) uses the Itanium C++ ABI and **libc++**,
  which is *not* compatible with libstdc++ either.
* UCRT and MSVCRT builds must not be mixed in one link (static libraries/object files), even with the
  same compiler.

A `std::string`, an exception or a class layout created by one of them cannot be passed to another.
Plain **C** libraries/DLLs that only expose `extern "C"` functions and do not share CRT objects
(`FILE*`, `malloc`/`free` across the boundary) can usually be mixed at the DLL level, but static
`.a` / `.lib` files should still come from the toolchain you link with.

Therefore **each toolchain gets its own library set**:

| Toolchain | Library root (default) |
|---|---|
| `msvc` | `lib_dependencies\` (unchanged) |
| `ucrt64` | `lib_dependencies_ucrt64\` |
| `mingw32` | `lib_dependencies_mingw32\` |
| `clang64` | `lib_dependencies_clang64\` |
| `clangarm64` | `lib_dependencies_clangarm64\` |
| `llvm-mingw` | `lib_dependencies_llvm-mingw\` |

The inner layout is the same for all: `<lib>\include\` and `<lib>\<x64|x86|arm64>\<Release|Debug>\<lib|dll>\`.
The applications you build must use the same toolchain as their libraries (and wxWidgets).

## 3. Check what is installed

```bat
tools\check_compilers.bat
```

prints a table (found / missing, version, targets, path) and, for everything that is missing, the
install commands. Options:

* `-q` - quiet: only (re)write the result file.
* `-o <file>` - write the result file somewhere else (also: environment variable `WXAC_TOOLCHAINS_INI`).

The result file is `%LOCALAPPDATA%\wxAppCreator\toolchains.ini` - one INI section per toolchain
(`[msvc]`, `[clang-cl]`, `[ucrt64]`, `[mingw32]`, `[clang64]`, `[clangarm64]`, `[llvm-mingw]`, `[cmake]`,
`[ninja]`) with `found=0/1`, `runnable=0/1`, `root=`, `bin=`, `version=`, `arches=`, the install hint
(`hint=`), and for MSYS2 environments `cmake=` / `ninja=` when the environment has its own. The
`[meta]` section has `host_arch=` (x64 / arm64 / x86) and `msys2_root=`. The build scripts
(`tools\toolchain.bat`) and the wxAppCreator GUI (Dependency Doctor) read this file; it is
per-user and per-PC, so it is not stored in the repository.

Where it looks:

* **MSVC**: `vswhere.exe` (any edition with the *MSVC x64/x86 build tools* component), version,
  toolset and `cl.exe`; arm64 if the *MSVC ARM64 build tools* component is installed.
* **MSYS2**: `%MSYS2_ROOT%`, `C:\msys64`, `%SystemDrive%\msys64`, `D:\msys64`, `%USERPROFILE%\msys64`,
  and the installer's uninstall entry in the registry. For each environment it checks `gcc`/`g++`
  (UCRT64, MINGW32) or `clang`/`clang++` (CLANG64, CLANGARM64), their version, and whether the
  environment has its own `cmake.exe` / `ninja.exe`.
* **llvm-mingw**: `%LLVM_MINGW_ROOT%`, `PATH`, `C:\llvm-mingw*`, `%SystemDrive%\llvm-mingw*`,
  `%ProgramFiles%\llvm-mingw*`, `%LOCALAPPDATA%\Programs\llvm-mingw*`, `%USERPROFILE%\llvm-mingw*`
  and the WinGet package folder `%LOCALAPPDATA%\Microsoft\WinGet\Packages\MartinStorsjo.LLVM-MinGW*`.
  Targets = which of `i686-`, `x86_64-`, `aarch64-w64-mingw32-clang++.exe` (with their sysroot) exist.
* **CMake / Ninja**: `PATH`, `%ProgramFiles%\CMake`, and the copies inside Visual Studio.

## 4. Installing

All WinGet ids below were checked against the official manifests in
[microsoft/winget-pkgs](https://github.com/microsoft/winget-pkgs/tree/master/manifests).

### CMake and Ninja (needed by every toolchain)

```bat
winget install --id Kitware.CMake -e
winget install --id Ninja-build.Ninja -e
```

Downloads: <https://cmake.org/download/>, <https://github.com/ninja-build/ninja/releases>.
MSYS2 environments can also provide their own (`<prefix>-cmake`, `<prefix>-ninja`, see below);
the build helper prefers those when present.

### MSVC (default toolchain)

```bat
winget install --id Microsoft.VisualStudio.2022.BuildTools -e --override "--add Microsoft.VisualStudio.Workload.VCTools --includeRecommended --passive"
```

or any Visual Studio edition from <https://visualstudio.microsoft.com/downloads/> with the
*Desktop development with C++* workload. Mind the licence terms (section 1).

### MSYS2 (UCRT64, MINGW32, CLANG64, CLANGARM64)

1. Install MSYS2 (default folder `C:\msys64`; set `MSYS2_ROOT` if you choose another one):

   ```bat
   winget install --id MSYS2.MSYS2 -e
   ```

   or the installer from <https://www.msys2.org/>.
2. Update it once (repeat until it says there is nothing to do; it may close the window the first time):

   ```bat
   C:\msys64\usr\bin\bash.exe -lc "pacman -Syu --noconfirm"
   ```

3. Install the environment(s) you want (from `cmd`, or without the `bash -lc "..."` wrapper inside any MSYS2 shell):

   | Environment | Command |
   |---|---|
   | UCRT64 (x64, GCC) | `C:\msys64\usr\bin\bash.exe -lc "pacman -S --needed --noconfirm mingw-w64-ucrt-x86_64-toolchain mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja"` |
   | MINGW32 (x86, GCC) | `C:\msys64\usr\bin\bash.exe -lc "pacman -S --needed --noconfirm mingw-w64-i686-toolchain mingw-w64-i686-ninja"` + Kitware CMake (MSYS2 has no `mingw-w64-i686-cmake`) |
   | CLANG64 (x64, Clang) | `C:\msys64\usr\bin\bash.exe -lc "pacman -S --needed --noconfirm mingw-w64-clang-x86_64-toolchain mingw-w64-clang-x86_64-cmake mingw-w64-clang-x86_64-ninja"` |
   | CLANGARM64 (arm64, Clang) | `C:\msys64\usr\bin\bash.exe -lc "pacman -S --needed --noconfirm mingw-w64-clang-aarch64-toolchain mingw-w64-clang-aarch64-cmake mingw-w64-clang-aarch64-ninja"` - **ARM64 Windows 11 hosts only** |

   The package prefixes are MSYS2's (`MINGW_PACKAGE_PREFIX`): `mingw-w64-ucrt-x86_64-`, `mingw-w64-i686-`,
   `mingw-w64-clang-x86_64-`, `mingw-w64-clang-aarch64-`. `<prefix>-toolchain` is the package group
   with the compiler, binutils/LLD, the C++ library, the headers and winpthreads.

CLANGARM64 is a *native* ARM64 environment: its `clang.exe` is an ARM64 program and does not run
on an x64 PC. To produce ARM64 libraries on an x64 PC use **llvm-mingw**.

### llvm-mingw

```bat
winget install --id MartinStorsjo.LLVM-MinGW.UCRT -e
```

(there is also `MartinStorsjo.LLVM-MinGW.MSVCRT`; prefer UCRT). Or download the zip from
<https://github.com/mstorsjo/llvm-mingw/releases>: `llvm-mingw-<date>-ucrt-x86_64.zip` on an x64 PC,
`llvm-mingw-<date>-ucrt-aarch64.zip` on an ARM64 PC (the suffix is the CPU the *compiler* runs on;
every zip targets i686, x86_64, armv7, aarch64). Unzip it, e.g. to `C:\llvm-mingw`, and set
`LLVM_MINGW_ROOT` to that folder if it is somewhere else.

## 5. Pinning versions

Libraries built with one compiler version should be rebuilt when the compiler changes in a way that
affects the ABI (rare for C, more frequent for C++ with GCC/libstdc++ and libc++ major versions).

* **MSYS2 is a rolling distribution** - `pacman -Syu` always moves to the newest packages. For
  reproducible builds:
  * record what you used: `C:\msys64\usr\bin\bash.exe -lc "pacman -Q" > msys2-packages.txt`;
  * do not run `pacman -Syu` in the middle of a release cycle;
  * archive the whole `C:\msys64` folder (e.g. 7-Zip) once it works - restoring it restores the
    exact toolchain; or keep the downloaded packages (`C:\msys64\var\cache\pacman\pkg`) and reinstall
    an old one with `pacman -U <file>` (old packages are also on <https://repo.msys2.org/>).
* **llvm-mingw** releases are date-tagged zips: keep the zip you used (e.g. in your artefact store),
  unzip each release into its own folder (`C:\llvm-mingw-20261215-ucrt-x86_64`) and point
  `LLVM_MINGW_ROOT` at the one to use. With WinGet: `winget install --id MartinStorsjo.LLVM-MinGW.UCRT -e --version <version>`
  and `winget pin add --id MartinStorsjo.LLVM-MinGW.UCRT` to stop upgrades.
* **MSVC**: the Visual Studio Installer can install a specific toolset (*MSVC v14.xx* individual components).
* **Library sources pinned for 32-bit MinGW**: fmt 12.2.x does not compile for 32-bit MinGW (GCC and
  Clang, in its x86 `long double` code), so the download scripts fetch fmt `12.1.0`, spdlog `v1.17.0`
  (which bundles fmt 12.1.0) and pin OpenXLSX-NX's bundled `third_party\fmt` to `12.1.0`, for every
  toolchain including MSVC. Re-download (`download_fmt.bat`, `download_spdlog.bat`,
  `download_openxlsx.bat`) to apply this to sources fetched earlier. Raise a pin only after an x86
  build of the new version works.

Re-run `tools\check_compilers.bat` after any change.

## 6. Building `lib_dependencies` with another toolchain

Every `tools\build_<lib>.bat` accepts `--toolchain <id>` (also `--toolchain=<id>`, or the environment
variable `WXAC_TOOLCHAIN`); without it the build is exactly the MSVC build it always was.

```bat
tools\build_zlib.bat --toolchain ucrt64 -y
tools\build_fmt.bat "D:\libs\lib_dependencies" --toolchain llvm-mingw -y
set WXAC_TOOLCHAIN=clang64
tools\setup_extra_libs.bat -y
```

What changes for a non-MSVC toolchain (implemented once in `tools\toolchain.bat`):

* **Output root**: `<lib_dependencies>_<toolchain>` next to the MSVC one (e.g. `lib_dependencies_ucrt64`,
  or `C:\CppLibs_ucrt64` when the scripts are given `C:\CppLibs`). Same inner layout.
* **Sources are shared**: all toolchains build from `<lib_dependencies>\preBuilds\<lib>`; build folders are
  separate (`preBuilds\<lib>\_build_<toolchain>\<arch>_<config>_<kind>`), so the MSVC `_build` folders are
  never touched. The `download_*.bat` scripts accept (and ignore) `--toolchain`.
* **Generator**: Ninja (single-config), one CMake build folder per arch x config x kind, with
  `CMAKE_BUILD_TYPE=Release|Debug` and `BUILD_SHARED_LIBS=OFF|ON` (plus the library's own static/shared
  switches), `CMAKE_C_COMPILER` / `CMAKE_CXX_COMPILER` / `CMAKE_RC_COMPILER` of the toolchain, and
  `CMAKE_SYSTEM_NAME=Windows` + `CMAKE_SYSTEM_PROCESSOR` (and, for Clang, `CMAKE_<LANG>_COMPILER_TARGET` = the target
  triple) only when the target cannot run on the build PC (arm64 from an x64 PC with llvm-mingw).
* **Architectures**: `ucrt64` x64, `mingw32` x86, `clang64` x64, `clangarm64` arm64, `llvm-mingw` x64 x86 arm64
  (whatever `check_compilers.bat` found). Libraries that MSVC builds for x64 only are built for the 64-bit
  arches only.
* **PATH** is prefixed with the toolchain's `bin` folder for the duration of the script. CMake/Ninja: the MSYS2
  environment's own when installed, otherwise the global ones.
* **File names**: `*.a` static libraries in `...\lib\`, `*.dll.a` import libraries + `*.dll` in `...\dll\`
  (MinGW naming, e.g. `libfmt.a`, `libfmt.dll.a`, `libfmt.dll`; Debug builds may carry a `d` suffix).
* **Runtime DLLs**: every `...\dll\` folder also gets the toolchain's runtime DLLs, because the library DLLs
  depend on them: GCC - `libstdc++-6.dll`, `libgcc_s_seh-1.dll` (x64) / `libgcc_s_dw2-1.dll` (x86),
  `libwinpthread-1.dll`; Clang (CLANG64, CLANGARM64, llvm-mingw) - `libc++.dll`, `libunwind.dll`,
  `libwinpthread-1.dll`. Ship them next to your exe (with their licence notices: GCC Runtime Library
  Exception, LLVM Apache-2.0 with LLVM exception, winpthreads MIT). Static builds (`...\lib\`) do not need
  them for the library itself, but a program built with the toolchain still needs them unless it links
  with `-static`.
* **Toolchain missing**: the script stops with the install hint from `check_compilers.bat`. The result file is
  created on the fly when it does not exist yet, and detection is repeated once when the requested
  toolchain is not in it (so a freshly installed toolchain is picked up).

### Per-library support

| Library | With `--toolchain` |
|---|---|
| zlib, fmt, freetype, libpng, libjpeg, minizip, zstd, libcurl, pugixml, spdlog, yyjson, capstone, muparser, nanomodbus, libxls, openxlsx | Built (static + shared). zlib is renamed to `libz.a` / `libz.dll.a` so libpng and minizip find it; build zlib first. libcurl uses Schannel (no OpenSSL needed). |
| bit7z | Static library only (as with MSVC). `7za.dll` is a plain C/COM DLL that does not depend on the C++ toolchain: it is copied from the MSVC output (`build_bit7z.bat` without `--toolchain`) when present, otherwise take it from the official 7-Zip "Extra" package. |
| abseil, asmjit, assimp, blend2d, ceres, flatbuffers, grpc, hdf5, imgui, ixwebsocket, jolt, llama_cpp, llvm, lmdb, mimalloc, nlopt, nng, onetbb, opencascade, opencv, protobuf, rocksdb, sdl3, treesitter, whisper_cpp, yaml_cpp, zeromq | Built with the same CMake options as the MSVC script. Libraries that MSVC builds for x64 only are built for x64/arm64 only; llvm is built as static libraries (`lib` folders) only. Not all of them were test-built with every toolchain; large projects (llvm, opencascade, opencv, grpc) can need extra options. |
| cgal, cli11, cpp_httplib, doctest, eigen, exprtk, glm, hnswlib, miniaudio, mlpack, nanobench, nlohmann_json, pocketfft, spectra, stb, taskflow, tomlplusplus, usearch | Header-only: headers are copied into the per-toolchain root. |
| duckdb, ffmpeg, onnxruntime, skia, wasmtime | Not available: the scripts stage official prebuilt MSVC binaries. The script prints `[INFO] <lib> is not available for <toolchain> (...)` and exits with 0. |
| yara | Not available: built with its Visual Studio solution (MSBuild); the MinGW autotools build is not scripted. |
| paho_mqtt | Not available yet: the two-stage C + C++ build is scripted for MSVC only. |
| wxWidgets, Boost, SQLite3, SQLite3MC, serial, Lua, libsodium, OpenSSL, PoDoFo, libusb, wxGraph | Core libraries that come from your own MSVC builds (`WXWIN`, `VC_*`): not built by these scripts. Build them with the same toolchain yourself (MSYS2 has packages for most of them) if you need them. |

### Helper scripts

```bat
tools\setup_extra_libs.bat --toolchain ucrt64 -y
tools\bundle_lib_dependencies.bat "D:\lib_dependencies" --toolchain ucrt64 -y
tools\check_cpp_libs_env.bat C:\CppLibs --toolchain ucrt64
```

* `setup_extra_libs.bat` passes `--toolchain` (and `-y`) on to every download and build script. `--heavy` is
  handled by `setup_extra_libs.bat` itself and is no longer passed on (it used to end up as the destination
  folder of the scripts).
* `bundle_lib_dependencies.bat --toolchain <id>` works on `<folder>_<id>` and lists the libraries built there;
  the MSVC sources (`WXWIN`, `VC_*`, `C:\CppLibs`) are not used.
* `check_cpp_libs_env.bat --toolchain <id>` audits `<libs_root>_<id>` (headers and `*.a` per arch/config) and
  does not read or propose environment variables.

### Not done yet: using these libraries from generated projects

The project generator still writes Visual Studio projects (`.vcxproj`) and the `libraries\*.json`
descriptions list MSVC library names (`*.lib`). Nothing in the generator links `*.a` / `*.dll.a` files or
uses a MinGW/Clang toolchain yet, so libraries built with `--toolchain` are for your own CMake projects for
now. Follow-up work: a CMake (or Ninja) project template, `.a` names in `libraries\*.json`, and copying the
toolchain runtime DLLs next to the generated exe.
