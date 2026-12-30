# wxAppCreator

GUI and command-line project generator for cross-platform **wxWidgets** C++ applications. Select your modules, third-party libraries, languages, themes, license, installer, and Git/GitHub options to generate a ready-to-build Visual Studio / CMake / Code::Blocks / VS Code project.

See [CHANGELOG.md](CHANGELOG.md), [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md), and [docs/PLAN.md](docs/PLAN.md).

## Key Features
- **85+ Supported C/C++ Libraries:** Automatic dependency resolution, conflict checks (e.g., FreeGLUT vs GLFW), x64-only filtering on Win32 builds, static (`Release`/`Debug`) and dynamic (`Release_DLL`/`Debug_DLL`) configurations, and generated `LICENSE.md` + `THIRD-PARTY-NOTICES.md`.
- **Deps Doctor:** Built-in dependency manager to scan your `CppLibs` root, verify `x64`/`x86` `.lib`/`.dll` presence, download & build libraries from source with incremental resume, configure `WXWIN`/`BOOST_ROOT`/`VC_*` environment variables, and monitor live CPU/thread usage with configurable CPU % and thermal throttling.
- **Multi-Toolchain Support:** Builds with **MSVC** (Visual Studio 2022/2026) by default; **MSYS2** (UCRT64, MinGW32, Clang64, ClangARM64) and **llvm-mingw** are also supported — see [docs/COMPILERS.md](docs/COMPILERS.md) and run `tools\check_compilers.bat`.
- **Interactive Showcase Modules:** Generated apps can include ready-to-run demos for **OpenCV + Tesseract OCR**, **whisper.cpp / llama.cpp / ONNX Runtime**, **OpenCASCADE (STEP) / Assimp / Jolt Physics / Ceres Solver**, **Skia / Blend2D**, and an **autonomous OpenGL (GLEW / FreeGLUT / GLFW)** shared-memory mirror process.

## Repository Structure
| Folder | Content |
|---|---|
| `skeleton/` | Base wxWidgets application template (`wxAppTemplate` kit) |
| `engine/` | Manifest loader, dependency & license resolver, project generator (no GUI) |
| `creator/` | wxWidgets wizard UI, Deps Doctor, and CLI (`wxAppCreatorCLI`) |
| `modules/` | Optional feature modules (`module.json` + headers/sources) |
| `libraries/` | Library metadata (`*.json`: env vars, licenses, architectures, link targets) |
| `presets/` | Saved module/library presets |
| `tools/` | `download_*.bat`, `build_*.bat`, `bundle_lib_dependencies.bat`, `generate_bundle_docs.ps1`, `check_compilers.bat` |
| `installer/` | Inno Setup scripts (`build_installer_withGui.bat`, `libs_env_wizard.ps1`, `pack_libs.ps1`) |
| `docs/` | Architecture plan, module survey, and [compilers / toolchains](docs/COMPILERS.md) |

## Configuration & Building Libraries From Source
1. **Clone & build `wxAppCreator`:** Open `wxAppCreator.sln` in Visual Studio (requires `WXWIN` pointing to wxWidgets 3.3.x) or run `cmake`.
2. **Build dependencies from source (free):**
   - Open **Deps Doctor** inside `wxAppCreator`, choose your **Libs Root** (e.g. `C:\CppLibs`) and **PreBuilds Root** (e.g. `C:\CppLibs_preBuild`), and run **Download** / **Build**.
   - Or run `tools\download_<id>.bat` and `tools\build_<id>.bat` from the command line.
3. **Set environment variables:** Use **Deps Doctor -> Set Env Vars** or run `installer\libs_env_wizard.ps1` to configure `WXWIN`, `BOOST_ROOT`, and `VC_*`.
4. **Build an installer:** Run `installer\build_installer_withGui.bat` (outputs to `installer\Output\`).

## Prebuilt Libraries & Commercial Support
Building the third-party libraries from source using the included `tools\download_*.bat` and `tools\build_*.bat` scripts is available with this repository.

However, the **ready-to-use prebuilt C++ library pack** (`wxAppCreator-libs.7z`, ~45 GB unpacked / ~4.25 GiB compressed, precompiled for `x64`/`x86` `Release`/`Debug` static & DLL with `LICENSE.md`, `THIRD-PARTY-NOTICES.md`, `BUILD_INSTRUCTIONS.md`, and `LICENSES\`) is **not part of the free distribution** and is provided separately under **commercial support**.

- **Archive checksum (`wxAppCreator-libs.7z`):**
  `SHA256: 04783a8f23eb5725212479e1a77b2fc562dc790a52fe8ac5d8d4153208b5582b`
- **Commercial inquiries & prebuilt SDK access:** Contact **Fation Coga** via ([mail](mailto:cogaf.git@gmail.com)) for the prebuilt library bundle, commercial licensing, or custom SDK/toolchain integration support.

## Versioning
`MAJOR.MINOR.PATCH[-PRERELEASE]+<commit_number>` where `<commit_number>` is `git rev-list --count HEAD - 1`.

## License
Mozilla Public License 2.0 (`MPL-2.0`) - Copyright (C) 2026 Fation Coga. See [LICENSE.md](LICENSE.md), [NOTICE](NOTICE), and [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
