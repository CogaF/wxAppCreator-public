param(
    [Parameter(Mandatory = $true)][string]$DestDir,
    [Parameter(Mandatory = $true)][string]$LibrariesDir,
    [string]$PrebuildsRoot = "",
    [string]$LibsRoot = "",
    [string]$Toolchain = "msvc",
    [string]$DocsOutDir = "",
    [string[]]$OnlyFolders = @()
)

$ErrorActionPreference = "Stop"

if (-not (Test-Path -LiteralPath $DestDir)) {
    Write-Error "Destination directory does not exist: $DestDir"
    exit 1
}
if (-not (Test-Path -LiteralPath $LibrariesDir)) {
    Write-Error "Libraries metadata directory does not exist: $LibrariesDir"
    exit 1
}

$DestDir = (Resolve-Path -LiteralPath $DestDir).Path
if ([string]::IsNullOrWhiteSpace($DocsOutDir)) {
    $DocsOutDir = $DestDir
} else {
    New-Item -ItemType Directory -Force -Path $DocsOutDir | Out-Null
    $DocsOutDir = (Resolve-Path -LiteralPath $DocsOutDir).Path
}
$LicensesOutRoot = Join-Path $DocsOutDir "LICENSES"
New-Item -ItemType Directory -Force -Path $LicensesOutRoot | Out-Null

# Common license/notice filename patterns
$LicensePatterns = @(
    "LICENSE*", "LICENCE*", "COPYING*", "COPYRIGHT*", "NOTICE*", "UNLICENSE*", "AUTHORS*"
)

function Find-UpstreamLicenseFiles {
    param([string[]]$SearchRoots)
    $found = @()
    $seenNames = @{}
    foreach ($root in $SearchRoots) {
        if ([string]::IsNullOrWhiteSpace($root) -or -not (Test-Path -LiteralPath $root)) { continue }
        # Depth 0 and Depth 1 only (avoid deep test/3rdparty noise)
        $candidates = @()
        $candidates += Get-ChildItem -LiteralPath $root -File -ErrorAction SilentlyContinue
        $subDirs = Get-ChildItem -LiteralPath $root -Directory -ErrorAction SilentlyContinue | Where-Object {
            $_.Name -notmatch '^(\.git|_build|_stage|test|tests|testing|examples|example|doc|docs|build|out)$'
        }
        foreach ($sd in $subDirs) {
            $candidates += Get-ChildItem -LiteralPath $sd.FullName -File -ErrorAction SilentlyContinue
        }
        foreach ($f in $candidates) {
            $matched = $false
            foreach ($pat in $LicensePatterns) {
                if ($f.Name -like $pat) { $matched = $true; break }
            }
            if ($matched -and -not $seenNames.ContainsKey($f.Name.ToLowerInvariant())) {
                $seenNames[$f.Name.ToLowerInvariant()] = $true
                $found += $f
            }
        }
        if ($found.Count -gt 0) { break }
    }
    return $found
}

# Folder aliases where C:\CppLibs uses a different directory name than libraries/*.json
$FolderAliases = @{
    "lua"       = @("lua-5.4", "libLua", "lua")
    "serial"    = @("wjwwood_serial", "serial")
    "wxwidgets" = @("wxWidgets", "wxWidgets-3.3.3", "wxwidgets")
}

# Load all library definitions
$jsonFiles = Get-ChildItem -LiteralPath $LibrariesDir -Filter "*.json" | Sort-Object Name
$bundledLibs = @()
$matchedFolders = @{}

foreach ($jf in $jsonFiles) {
    try {
        $meta = Get-Content -LiteralPath $jf.FullName -Raw -Encoding UTF8 | ConvertFrom-Json
    } catch {
        continue
    }
    if (-not $meta -or -not $meta.id) { continue }

    $defaultFolder = if ($meta.folder) { [string]$meta.folder } else { [string]$meta.id }
    $candidates = @($defaultFolder)
    if ($FolderAliases.ContainsKey([string]$meta.id)) {
        $candidates = $FolderAliases[[string]$meta.id] + $candidates
    }

    $folderName = $null
    $libDestPath = $null
    foreach ($cand in $candidates) {
        if ($OnlyFolders.Count -gt 0 -and ($OnlyFolders -notcontains $cand)) { continue }
        $p = Join-Path $DestDir $cand
        if (Test-Path -LiteralPath $p) {
            $folderName = $cand
            $libDestPath = $p
            break
        }
    }
    if (-not $libDestPath) { continue }
    $matchedFolders[$folderName.ToLowerInvariant()] = $true

    # Detect architectures and link kinds present in DestDir
    $arches = @()
    foreach ($a in @("x64", "x86")) {
        if (Test-Path -LiteralPath (Join-Path $libDestPath $a)) { $arches += $a }
    }
    $archSummary = if ($arches.Count -gt 0) { $arches -join ", " } else { "header-only / arch-neutral" }

    # Collect upstream license files
    $searchRoots = @()
    if (-not [string]::IsNullOrWhiteSpace($PrebuildsRoot)) {
        $searchRoots += (Join-Path $PrebuildsRoot $meta.id)
        if ($folderName -ne $meta.id) { $searchRoots += (Join-Path $PrebuildsRoot $folderName) }
    }
    $searchRoots += $libDestPath
    if (-not [string]::IsNullOrWhiteSpace($LibsRoot)) {
        $searchRoots += (Join-Path $LibsRoot $folderName)
    }
    if ($meta.envVar -and (Test-Path "Env:$($meta.envVar)")) {
        $envPath = (Get-Item "Env:$($meta.envVar)").Value
        if ($envPath) { $searchRoots += $envPath }
    }

    $licFiles = Find-UpstreamLicenseFiles -SearchRoots $searchRoots
    $copiedLicRel = @()
    if ($licFiles.Count -gt 0) {
        $libLicDir = Join-Path $LicensesOutRoot $meta.id
        New-Item -ItemType Directory -Force -Path $libLicDir | Out-Null
        foreach ($lf in $licFiles) {
            Copy-Item -LiteralPath $lf.FullName -Destination (Join-Path $libLicDir $lf.Name) -Force
            $copiedLicRel += "LICENSES/$($meta.id)/$($lf.Name)"
        }
    }

    $bundledLibs += [PSCustomObject]@{
        Id         = [string]$meta.id
        Name       = if ($meta.name) { [string]$meta.name } else { [string]$meta.id }
        Folder     = $folderName
        Version    = if ($meta.version) { [string]$meta.version } else { "-" }
        License    = if ($meta.license) { [string]$meta.license } else { "See upstream" }
        Url        = if ($meta.url) { [string]$meta.url } else { "-" }
        EnvVar     = if ($meta.envVar) { [string]$meta.envVar } else { "-" }
        Arches     = $archSummary
        DefaultLink = if ($meta.defaultLink) { [string]$meta.defaultLink } else { "-" }
        LicFiles   = $copiedLicRel
    }
}

# Extra folders present in CppLibs that are not in libraries/*.json
$ExtraLibMeta = @{
    "lua_builder" = @{ Id = "lua_builder"; Name = "Lua Builder";      Version = "5.4.x"; License = "MIT";                  Url = "https://www.lua.org/";                                                    EnvVar = "VC_LUA" }
    "ni_visa"     = @{ Id = "ni_visa";     Name = "NI-VISA";          Version = "-";     License = "NI Software License";  Url = "https://www.ni.com/en/support/downloads/drivers/download.ni-visa.html";   EnvVar = "-" }
    "visa"        = @{ Id = "visa";        Name = "VISA (IVI)";       Version = "-";     License = "IVI / Vendor License"; Url = "https://www.ivifoundation.org/";                                          EnvVar = "-" }
    "pgsql"       = @{ Id = "pgsql";       Name = "PostgreSQL (libpq)"; Version = "-";   License = "PostgreSQL";           Url = "https://www.postgresql.org/";                                             EnvVar = "-" }
    "zmq"         = @{ Id = "zmq";         Name = "ZeroMQ (legacy)";  Version = "-";     License = "MPL-2.0";              Url = "https://zeromq.org/";                                                     EnvVar = "VC_ZEROMQ" }
}

foreach ($dir in (Get-ChildItem -LiteralPath $DestDir -Directory -ErrorAction SilentlyContinue | Sort-Object Name)) {
    if ($dir.Name -match '^(\.|\$|LICENSES$|preBuilds$|_build$|out$|tmp$|System Volume Information$)') { continue }
    if ($OnlyFolders.Count -gt 0 -and ($OnlyFolders -notcontains $dir.Name)) { continue }
    $key = $dir.Name.ToLowerInvariant()
    if ($matchedFolders.ContainsKey($key)) { continue }

    $extra = if ($ExtraLibMeta.ContainsKey($key)) { $ExtraLibMeta[$key] } else {
        @{ Id = $dir.Name; Name = $dir.Name; Version = "-"; License = "See upstream"; Url = "-"; EnvVar = "-" }
    }
    $arches = @()
    foreach ($a in @("x64", "x86")) {
        if (Test-Path -LiteralPath (Join-Path $dir.FullName $a)) { $arches += $a }
    }
    $archSummary = if ($arches.Count -gt 0) { $arches -join ", " } else { "header-only / arch-neutral" }

    $licFiles = Find-UpstreamLicenseFiles -SearchRoots @($dir.FullName)
    $copiedLicRel = @()
    if ($licFiles.Count -gt 0) {
        $libLicDir = Join-Path $LicensesOutRoot $extra.Id
        New-Item -ItemType Directory -Force -Path $libLicDir | Out-Null
        foreach ($lf in $licFiles) {
            Copy-Item -LiteralPath $lf.FullName -Destination (Join-Path $libLicDir $lf.Name) -Force
            $copiedLicRel += "LICENSES/$($extra.Id)/$($lf.Name)"
        }
    }

    $bundledLibs += [PSCustomObject]@{
        Id          = $extra.Id
        Name        = $extra.Name
        Folder      = $dir.Name
        Version     = $extra.Version
        License     = $extra.License
        Url         = $extra.Url
        EnvVar      = $extra.EnvVar
        Arches      = $archSummary
        DefaultLink = "-"
        LicFiles    = $copiedLicRel
    }
}

$bundledLibs = $bundledLibs | Sort-Object Name

$today = (Get-Date).ToString("yyyy-MM-dd")

# ----------------------------------------------------------------------------
# 1. LICENSE.md
# ----------------------------------------------------------------------------
$licenseMd = @"
# wxAppCreator Prebuilt Dependencies Bundle - License & Distribution Notice

Generated: $today
Toolchain: $Toolchain
Bundled libraries: $($bundledLibs.Count)

## 1. Bundle Packaging & Build Scripts
The curation, directory layout, and build/packaging automation scripts are part of **wxAppCreator**
(Copyright (C) 2026 Fation Coga).

## 2. Third-Party Libraries
Every third-party library inside this archive remains the intellectual property of its respective
authors and is licensed strictly under its own upstream open-source license.

- See **[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md)** for the full inventory of bundled libraries,
  versions, SPDX license identifiers, and upstream source URLs.
- See **`LICENSES/<library_id>/`** for the verbatim upstream `LICENSE` / `COPYING` / `NOTICE` files
  collected from each library's source repository.

## 3. LGPL & Copyleft Compliance Note
Several libraries in this bundle (including **wxWidgets**, **PoDoFo**, **OpenCASCADE**, **FFmpeg**,
**CGAL**, **NLopt**, and **libusb**) are licensed under **LGPL** (or LGPL with exception):
- Both static (`lib\`) and dynamic (`dll\`) binaries are provided where supported so downstream
  applications can dynamically link LGPL libraries (e.g. via `Release_DLL` / `Debug_DLL` or
  per-library DLLs) to satisfy LGPL relinking requirements.
- When redistributing applications built against these libraries, retain `THIRD-PARTY-NOTICES.md`
  and the relevant upstream license texts from `LICENSES/` in your product's documentation or
  about dialog, and provide corresponding source / build instructions (see
  **[BUILD_INSTRUCTIONS.md](BUILD_INSTRUCTIONS.md)**) where required by LGPL/GPL/MPL.
"@
Set-Content -LiteralPath (Join-Path $DocsOutDir "LICENSE.md") -Value $licenseMd -Encoding UTF8

# ----------------------------------------------------------------------------
# 2. THIRD-PARTY-NOTICES.md
# ----------------------------------------------------------------------------
$noticesSb = New-Object System.Text.StringBuilder
[void]$noticesSb.AppendLine("# Third-Party Notices")
[void]$noticesSb.AppendLine("")
[void]$noticesSb.AppendLine("This bundle contains **$($bundledLibs.Count)** prebuilt/staged C/C++ libraries (generated $today, toolchain: ``$Toolchain``).")
[void]$noticesSb.AppendLine("Each library is governed by its own upstream license. Verbatim license texts (when present in source) are stored under ``LICENSES/<id>/``.")
[void]$noticesSb.AppendLine("")
[void]$noticesSb.AppendLine("| Library | Folder | Version | License (SPDX) | Architectures | Env Var | Source | License Files |")
[void]$noticesSb.AppendLine("|---|---|---|---|---|---|---|---|")

foreach ($b in $bundledLibs) {
    $licLinks = if ($b.LicFiles.Count -gt 0) {
        ($b.LicFiles | ForEach-Object { "[$(Split-Path $_ -Leaf)]($_)" }) -join ", "
    } else {
        "See upstream URL"
    }
    [void]$noticesSb.AppendLine("| $($b.Name) | ``$($b.Folder)`` | $($b.Version) | ``$($b.License)`` | $($b.Arches) | ``$($b.EnvVar)`` | $($b.Url) | $licLinks |")
}

Set-Content -LiteralPath (Join-Path $DocsOutDir "THIRD-PARTY-NOTICES.md") -Value $noticesSb.ToString() -Encoding UTF8

# ----------------------------------------------------------------------------
# 3. BUILD_INSTRUCTIONS.md
# ----------------------------------------------------------------------------
$buildSb = New-Object System.Text.StringBuilder
[void]$buildSb.AppendLine("# Build & Usage Instructions")
[void]$buildSb.AppendLine("")
[void]$buildSb.AppendLine("Generated: $today | Toolchain: ``$Toolchain`` | Libraries: **$($bundledLibs.Count)**")
[void]$buildSb.AppendLine("")
[void]$buildSb.AppendLine("## 1. Quick Start (Using the Prebuilt Bundle)")
[void]$buildSb.AppendLine("1. Extract this archive to a clean path without spaces, e.g. ``C:\CppLibs``.")
[void]$buildSb.AppendLine("2. Configure environment variables (``WXWIN``, ``BOOST_ROOT``, and ``VC_*``):")
[void]$buildSb.AppendLine("   - **Option A (GUI):** Open ``wxAppCreator`` -> **Deps Doctor** -> click **Set Env Vars** pointing to ``C:\CppLibs``.")
[void]$buildSb.AppendLine("   - **Option B (CLI):** Run ``installer\libs_env_wizard.ps1`` from the ``wxAppCreator`` repository.")
[void]$buildSb.AppendLine("   - **Option C (Portable):** Place the extracted ``lib_dependencies`` folder next to ``wxAppCreator.exe`` or select it via **Browse & Scan...**.")
[void]$buildSb.AppendLine("")
[void]$buildSb.AppendLine("## 2. ABI & Configuration Layout")
if ($Toolchain -eq "msvc") {
    [void]$buildSb.AppendLine("- **Compiler / ABI:** Visual Studio 2022/2026 MSVC (v143/v145 compatible), Windows SDK 10.")
    [void]$buildSb.AppendLine("- **C++ Runtime (CRT):** Dynamic CRT (``/MD`` for ``Release``, ``/MDd`` for ``Debug``).")
    [void]$buildSb.AppendLine("- **Folder layout per library:**")
    [void]$buildSb.AppendLine("  - ``include\`` - public headers")
    [void]$buildSb.AppendLine("  - ``x64\Release\lib\`` & ``x64\Debug\lib\`` - static ``.lib`` archives")
    [void]$buildSb.AppendLine("  - ``x64\Release\dll\`` & ``x64\Debug\dll\`` - shared ``.dll`` + import ``.lib`` files")
    [void]$buildSb.AppendLine("  - ``x86\...`` - 32-bit equivalents (for libraries that support x86)")
} else {
    [void]$buildSb.AppendLine("- **Toolchain:** ``$Toolchain`` (MSYS2 / MinGW / Clang).")
    [void]$buildSb.AppendLine("- **Folder layout:** ``<lib>\include\``, ``<lib>\lib\``, ``<lib>\bin\``.")
}
[void]$buildSb.AppendLine("")
[void]$buildSb.AppendLine("## 3. Rebuilding Any Library From Source")
[void]$buildSb.AppendLine("All libraries in this bundle can be downloaded and rebuilt from their upstream repositories using the scripts in ``wxAppCreator\tools\`` (or via **Deps Doctor** in ``wxAppCreator``):")
[void]$buildSb.AppendLine("")
[void]$buildSb.AppendLine('```bat')
[void]$buildSb.AppendLine("set LIBS_ROOT=C:\CppLibs")
[void]$buildSb.AppendLine("set PREBUILDS_ROOT=C:\CppLibs_preBuild")
[void]$buildSb.AppendLine("call tools\download_<id>.bat ""%LIBS_ROOT%"" -y")
[void]$buildSb.AppendLine("call tools\build_<id>.bat ""%LIBS_ROOT%"" -y")
[void]$buildSb.AppendLine('```')
[void]$buildSb.AppendLine("")
[void]$buildSb.AppendLine("### Prerequisites for Rebuilding")
[void]$buildSb.AppendLine("- **Git**, **CMake** (>= 3.24), **PowerShell**, and **Visual Studio** (C++ Desktop workload) or **MSYS2**.")
[void]$buildSb.AppendLine("- Optional tools used by specific libraries: **Python 3**, **Ninja**, **NASM** (OpenSSL/libjpeg), **LLVM/Clang**.")
[void]$buildSb.AppendLine("")
[void]$buildSb.AppendLine("## 4. Bundled Library Environment Variables")
[void]$buildSb.AppendLine("| ID | Library | Env Var | Upstream Source |")
[void]$buildSb.AppendLine("|---|---|---|---|")
foreach ($b in $bundledLibs) {
    [void]$buildSb.AppendLine("| ``$($b.Id)`` | $($b.Name) | ``$($b.EnvVar)`` | $($b.Url) |")
}

Set-Content -LiteralPath (Join-Path $DocsOutDir "BUILD_INSTRUCTIONS.md") -Value $buildSb.ToString() -Encoding UTF8

Write-Host "[DOCS] Generated LICENSE.md, THIRD-PARTY-NOTICES.md, BUILD_INSTRUCTIONS.md and LICENSES\ ($($bundledLibs.Count) libraries)."
