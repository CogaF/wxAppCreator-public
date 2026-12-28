# wxAppCreator – implementation plan

Private repo `CogaF/wxAppCreator`. Public `template` is not touched (except versioning — see open question).

## Repo layout
```
wxAppCreator/
  creator/            C++20 wxWidgets app (GUI wizard + CLI: --config project.json --dry-run)
  engine/             no-GUI core: manifest loader, dependency resolver, file generator, vcxproj/sln editor
  skeleton/           base app (copied from template main, then evolves independently)
  modules/<name>/     module.json + include/ src/ languages/ snippets
  presets/            *.json (e.g. serial-tool, encrypted-db-app)
  tools/              version (commit count), publish, fetch-deps scripts
  tests/              engine self-tests (generate into temp dir, diff against expected)
```

## module.json (draft)
```json
{ "id": "pdf", "name": "PDF output (PoDoFo)", "default": true,
  "requires": ["zlib", "openssl", "freetype"], "conflicts": [],
  "files": ["include/PdfOut.h", "src/PdfOut.cpp"],
  "defines": ["APP_WITH_PDF"], "libs": ["podofo.lib"],
  "dependency": { "lib": "podofo", "envVar": "VC_PODOFO", "license": "LGPL-2.0",
                  "modes": ["envvar", "binaries", "sources", "submodule", "vcpkg"] },
  "menu": [{ "path": "File/Export PDF...", "handler": "OnExportPdf" }] }
```

## Wizard pages
1. Identity (name, identifier, folder, author, contact, description, icon text)
2. Builds (x64/Win32 × Debug/Release × static/DLL)
3. Modules (all ticked by default, auto-resolve requires/conflicts; SQLite: plain / SQLite3MC + cipher / SQLCipher)
4. Languages (choose any; stub `language-xx.xml`)
5. Themes (light/dark/system, accent, custom palette, live preview)
6. Licence: type (proprietary "all rights reserved" / LGPL / GPL / MIT / BSD / Apache / ...) and holder name (default: git user.name) → LICENSE.md, SPDX/copyright headers, About; warns when a chosen library is incompatible (e.g. GPL lib in a proprietary app)
7. Dependencies, for each lib: mode, env var name, scope user/machine (admin warning, elevated helper), location `dependencies/<lib>-<ver>` or shared root
8. Installer (Inno Setup on/off, options)
9. Git / GitHub
10. Preview (file tree, dry run) → Generate → optional test build
Save/load preset at any page. Writes `wxappcreator.lock` (creator version + modules) into the project for later upgrades.

## Library lookup in generated projects
`Directory.Build.props`: use the env var if it is set, otherwise `$(SolutionDir)dependencies\<lib>`. Binaries are gitignored and fetched by `tools/fetch-deps.ps1`. THIRD-PARTY-NOTICES.md is generated from the chosen modules.

## Versioning
SemVer major.minor.patch + build = `git rev-list --count HEAD` (from 0, same on every device). Remove BuildCounter.txt. CHANGELOG.md is kept from now on.

## Steps (each one a separate commit you can test, committed only when you say so)
| # | Step | Who |
|---|---|---|
| 1 | Repo scaffold, skeleton copied, versioning via commit count, CHANGELOG | flash |
| 2 | engine: manifest loader + resolver + self-tests | inherit |
| 3 | engine: generator (port NewProject.ps1 logic: rename, GUIDs, sln/vcxproj pruning, AppInfo, icon) | inherit |
| 4 | CLI mode + presets | inherit |
| 5 | GUI wizard pages 1–3, 9–10 | inherit |
| 6 | Dependencies page + env var setup (user/machine) + fetch-deps | inherit |
| 7 | Languages, themes, licence pages | inherit |
| 8 | Modules extracted from DB_Tools / LedgerVault / SerialPM / wxHexLab (one commit per group) | flash/inherit |
| 9 | Installer page, lock file + "upgrade existing project" | inherit |
| 10 | Extras: dependency doctor, CI workflow, crash dump, update checker, shortcut editor, recent files | inherit |

> [!NOTE]
> Builds are checked here on Linux (wx 3.2, MinGW cross-compile for anything that includes windows.h, checked against windows.h macro names). The final MSVC build needs your Windows PC.
