# Module survey (candidates for modules/)

From DB_Tools, LedgerVault, SerialPM, wxHexLab (2026-11-20). Not reachable yet: TomotInventory,
the graph/reactor-control repo.

| Source | Module | Purpose | Deps | Effort |
|---|---|---|---|---|
| DB_Tools / LedgerVault core | Database (SQLite3MC) | encrypted SQLite, 10 ciphers, WAL | sqlite3mc | low |
| DB_Tools | KeyStore, Vault, SecurityDialogs | Argon2id + XChaCha20 envelope encryption, admin/recovery/user slots | libsodium, sqlite3mc | low-med |
| DB_Tools | PdfOut | PDF tables/invoices, Unicode fonts, AES-256 | PoDoFo (+deps) | med |
| DB_Tools | Importer | CSV/TSV/xlsx/xls/ods reader, type guessing | STL | med |
| DB_Tools | Exporter | SQL dialects, CSV, JSON, DB copy | sqlite3mc | med |
| DB_Tools | Expr, SqlFunctions | formula -> safe SQL, stats UDFs | sqlite3mc | med |
| DB_Tools | Wildcard, CellClip | wildcard SQL builder, Excel-style copy/paste | STL | low |
| DB_Tools | FormDialog, SelectAll, ToolWindow | field-grid dialog, global Ctrl+A, modeless window manager | wx | low |
| DB_Tools | Tasks, Background | task/progress/cancel, non-blocking runner | wx | low |
| DB_Tools | ImageCodec | WIC/wxImage PNG+JPEG without libjpeg clashes | wx, WIC | low |
| DB_Tools | publish_release.ps1, install_hooks.ps1 | GitHub release zip + SHA-256 | gh | low |
| LedgerVault | PlotView | time plot: dual Y, zoom/pan, crosshair, downsampling | wx | low |
| LedgerVault | ErrorReport | copyable diagnostic dialog, secrets scrubbed | wx | low |
| LedgerVault | HttpFetch, WindowsHello | WinHTTP client; DPAPI + Windows Hello | winhttp, WinRT | low |
| LedgerVault | Theme, AppearanceDialog, HomeTiles | system dark mode, accents, dashboard tiles | wx | low-med |
| LedgerVault | Json | zero-dep JSON writer/reader | STL | low |
| SerialPM | Ed25519, License, MachineId | signed offline licences | STL | low |
| SerialPM | LuaEngine | sandboxed Lua 5.4 scripting | Lua 5.4 | med |
| SerialPM | RotatingLog, Cli | rotating log; CLI parser + JUnit XML | STL | low |
| SerialPM | SectionPanel, TextSize, PreferencesDialog | collapsible panels, UI font scaling, feature profiles | wx | low |
| SerialPM | NetPort, SendHistory, ConsoleFilter | TCP/RFC2217, send history, filters | sockets | low |
| wxHexLab | Document, Search, HexView, ProgressRunner | huge-file piece table + undo, streaming search, hex widget | wx | low-med |
| wxHexLab | Checksum, FileTools | CRC/Adler/MD5/SHA; compare, split/join, shred | STL | low |
| wxHexLab | update_build_info.py, update_projects.py | build info header; sources.txt -> .cbp/.vcxproj | Python | low |

Missing everywhere (new): crash dump handler, update checker, shortcut editor, reusable recent-files list.

Libraries and env vars in use: `WXWIN`, `VC_SQLITE`, `VC_SQLITE_3MC`, `VC_SODIUM`, `VC_PODOFO`,
`VC_WJWWOOD_SERIAL`, `VC_LUA`.
