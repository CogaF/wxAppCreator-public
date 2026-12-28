# Copyright (C) 2026 Fation Coga
# SPDX-License-Identifier: LicenseRef-Proprietary
# This file is part of wxAppCreator (private source; see LICENSE.md).
#
# Archives selected C++ library folders from -LibsRoot into a compressed .7z archive (-OutArchive)
# using 7z.exe / 7za.exe / 7zr.exe, keeping clean relative paths (<LibFolder>\...).

[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$LibsRoot,
    [Alias('OutZip')][Parameter(Mandatory = $true)][string]$OutArchive,
    [string]$Folders = '',          # Semicolon-separated top-level folder names (empty = all)
    [string]$SevenZipExe = '',
    [switch]$ExcludeIntermediate
)

$ErrorActionPreference = 'Stop'

if (-not (Test-Path -LiteralPath $LibsRoot -PathType Container)) {
    Write-Error "Libraries root not found: $LibsRoot"
    exit 1
}

function Find-SevenZip([string]$preferred) {
    $candidates = @()
    if ($preferred) { $candidates += $preferred }
    $candidates += @(
        (Join-Path $env:ProgramFiles '7-Zip\7z.exe'),
        (Join-Path ${env:ProgramFiles(x86)} '7-Zip\7z.exe'),
        (Join-Path $env:LOCALAPPDATA 'Programs\7-Zip\7z.exe'),
        (Join-Path $PSScriptRoot 'redist\7zr.exe')
    )
    foreach ($c in $candidates) {
        if ($c -and (Test-Path -LiteralPath $c -PathType Leaf)) { return $c }
    }
    foreach ($cmd in @('7z.exe', '7za.exe', '7zr.exe')) {
        $found = Get-Command $cmd -ErrorAction SilentlyContinue
        if ($found) { return $found.Source }
    }
    return $null
}

$exe = Find-SevenZip $SevenZipExe
if (-not $exe) {
    $redistDir = Join-Path $PSScriptRoot 'redist'
    if (-not (Test-Path -LiteralPath $redistDir)) { New-Item -ItemType Directory -Path $redistDir -Force | Out-Null }
    $dlTarget = Join-Path $redistDir '7zr.exe'
    Write-Host "7-Zip not found locally; downloading standalone 7zr.exe into $dlTarget ..."
    Invoke-WebRequest -Uri 'https://www.7-zip.org/a/7zr.exe' -OutFile $dlTarget -UseBasicParsing
    $exe = $dlTarget
}
Write-Host "Using 7-Zip compressor: $exe"

$skipTopDirs = @('.git', '.vs', 'preBuilds', '_build', 'out', 'tmp', '$RECYCLE.BIN', 'System Volume Information')

$selectedDirs = @()
if ([string]::IsNullOrWhiteSpace($Folders)) {
    $selectedDirs = Get-ChildItem -LiteralPath $LibsRoot -Directory | Where-Object {
        $skipTopDirs -notcontains $_.Name -and (-not $_.Name.StartsWith('.'))
    }
} else {
    $wanted = $Folders.Split(';', [System.StringSplitOptions]::RemoveEmptyEntries) | ForEach-Object { $_.Trim() }
    foreach ($name in $wanted) {
        $full = Join-Path $LibsRoot $name
        if (Test-Path -LiteralPath $full -PathType Container) {
            $selectedDirs += (Get-Item -LiteralPath $full)
        } else {
            Write-Warning "Skipping missing library folder: $name"
        }
    }
}

if ($selectedDirs.Count -eq 0) {
    Write-Error "No library folders selected to package from $LibsRoot"
    exit 1
}

$outDir = Split-Path -Parent $OutArchive
if ($outDir -and -not (Test-Path -LiteralPath $outDir)) {
    New-Item -ItemType Directory -Path $outDir -Force | Out-Null
}
if (Test-Path -LiteralPath $OutArchive) {
    Remove-Item -LiteralPath $OutArchive -Force
}

$listFile = [System.IO.Path]::GetTempFileName()
try {
    $utf8NoBom = New-Object System.Text.UTF8Encoding($false)
    $relNames = $selectedDirs | ForEach-Object { $_.Name }
    [System.IO.File]::WriteAllLines($listFile, $relNames, $utf8NoBom)

    $args7z = @('a', '-t7z', '-mx=5', '-mmt=on', '-y')
    if ($ExcludeIntermediate) {
        foreach ($ex in @('.git', '.vs', '_build', 'obj', 'preBuilds', 'CMakeFiles')) {
            $args7z += "-xr!$ex"
        }
    }
    $args7z += $OutArchive
    $args7z += "@$listFile"

    Write-Host "Packing $($selectedDirs.Count) library folder(s) from '$LibsRoot' -> '$OutArchive' ..."
    Push-Location -LiteralPath $LibsRoot
    try {
        & $exe @args7z
        if ($LASTEXITCODE -ne 0) {
            Write-Error "7-Zip exited with code $LASTEXITCODE"
            exit $LASTEXITCODE
        }
    } finally {
        Pop-Location
    }

    # Add LICENSE.md, THIRD-PARTY-NOTICES.md, BUILD_INSTRUCTIONS.md, and LICENSES/ for selected libraries
    $genDocs = Join-Path $PSScriptRoot '..\tools\generate_bundle_docs.ps1'
    $libsMeta = Join-Path $PSScriptRoot '..\libraries'
    if ((Test-Path -LiteralPath $genDocs) -and (Test-Path -LiteralPath $libsMeta)) {
        $docsStage = Join-Path ([System.IO.Path]::GetTempPath()) ("wxac_bundle_docs_" + [Guid]::NewGuid().ToString("N"))
        try {
            $preRoot = if ($env:PREBUILDS_ROOT) { $env:PREBUILDS_ROOT } else { "" }
            & $genDocs -DestDir $LibsRoot -LibrariesDir $libsMeta -PrebuildsRoot $preRoot -LibsRoot $LibsRoot -DocsOutDir $docsStage -OnlyFolders ($selectedDirs | ForEach-Object { $_.Name })
            & $exe a -t7z -mx=5 -mmt=on -y $OutArchive "$docsStage\*"
            if ($LASTEXITCODE -ne 0) {
                Write-Warning "Failed to add license/notice docs to $OutArchive (exit $LASTEXITCODE)"
            }
        } finally {
            if (Test-Path -LiteralPath $docsStage) { Remove-Item -LiteralPath $docsStage -Recurse -Force -ErrorAction SilentlyContinue }
        }
    }
} finally {
    if (Test-Path -LiteralPath $listFile) { Remove-Item -LiteralPath $listFile -Force -ErrorAction SilentlyContinue }
}

$archMB = [Math]::Round(((Get-Item -LiteralPath $OutArchive).Length / 1MB), 1)
Write-Host "Created 7z archive ($archMB MB): $OutArchive"
exit 0
