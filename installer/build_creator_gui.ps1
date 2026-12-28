# Copyright (C) 2026 Fation Coga
# SPDX-License-Identifier: LicenseRef-Proprietary
# This file is part of wxAppCreator (private source; see LICENSE.md).
#
# Installer Builder GUI for wxAppCreator: lets the user pick build variants,
# install privilege mode, reuse an existing wxAppCreator-libs.7z (or ask to re-pack),
# and browse/select C++ library folders to bundle alongside setup.exe.

[CmdletBinding()]
param(
    [string]$AppName = 'wxAppCreator',
    [string]$HasX64Static  = '0',
    [string]$HasX64Dynamic = '0',
    [string]$HasX86Static  = '0',
    [string]$HasX86Dynamic = '0',
    [string]$DefaultLibsRoot = '',
    [string]$ExistingLibs7z  = '',
    [string]$ExistingLibsZip = '',
    [Parameter(Mandatory = $true)][string]$OutFile
)

Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
[System.Windows.Forms.Application]::EnableVisualStyles()

if ([string]::IsNullOrWhiteSpace($DefaultLibsRoot)) {
    foreach ($candidate in @(
        $(if ($env:VC_BOOST) { Split-Path -Parent $env:VC_BOOST } else { '' }),
        $(if ($env:WXWIN) { Split-Path -Parent $env:WXWIN } else { '' }),
        'C:\CppLibs',
        'C:\CppLibs'
    )) {
        if ($candidate -and (Test-Path -LiteralPath $candidate -PathType Container)) {
            $DefaultLibsRoot = $candidate
            break
        }
    }
}

$existingArchive = ''
$existingKind = ''
if ($ExistingLibs7z -and (Test-Path -LiteralPath $ExistingLibs7z -PathType Leaf)) {
    $existingArchive = $ExistingLibs7z; $existingKind = '7z'
} elseif ($ExistingLibsZip -and (Test-Path -LiteralPath $ExistingLibsZip -PathType Leaf)) {
    $existingArchive = $ExistingLibsZip; $existingKind = 'zip'
}
$hasExisting = ($existingArchive -ne '')

$bg     = [System.Drawing.Color]::FromArgb(34, 38, 46)
$panel  = [System.Drawing.Color]::FromArgb(46, 52, 64)
$fg     = [System.Drawing.Color]::FromArgb(232, 236, 242)
$fgDim  = [System.Drawing.Color]::FromArgb(148, 158, 175)
$accent = [System.Drawing.Color]::FromArgb(90, 180, 240)
$warn   = [System.Drawing.Color]::FromArgb(255, 175, 95)
$okCol  = [System.Drawing.Color]::FromArgb(130, 220, 145)

$form = New-Object System.Windows.Forms.Form
$form.Text = "Installer Builder - $AppName + C++ Libraries (.7z)"
$form.Size = New-Object System.Drawing.Size(680, 795)
$form.StartPosition = 'CenterScreen'
$form.FormBorderStyle = 'FixedDialog'
$form.MaximizeBox = $false
$form.MinimizeBox = $false
$form.BackColor = $bg
$form.ForeColor = $fg
$form.Font = New-Object System.Drawing.Font('Segoe UI', 9)

function New-Label($text, $x, $y, $w, $h, $color = $fg) {
    $l = New-Object System.Windows.Forms.Label
    $l.Text = $text; $l.Location = New-Object System.Drawing.Point($x, $y)
    $l.Size = New-Object System.Drawing.Size($w, $h); $l.ForeColor = $color
    return $l
}

function New-Group($title, $x, $y, $w, $h) {
    $g = New-Object System.Windows.Forms.GroupBox
    $g.Text = $title; $g.Location = New-Object System.Drawing.Point($x, $y)
    $g.Size = New-Object System.Drawing.Size($w, $h); $g.ForeColor = $accent
    return $g
}

function New-Check($text, $x, $y, $w, $checked, $enabled = $true) {
    $c = New-Object System.Windows.Forms.CheckBox
    $c.Text = $text; $c.Location = New-Object System.Drawing.Point($x, $y)
    $c.Size = New-Object System.Drawing.Size($w, 22); $c.Checked = $checked
    $c.Enabled = $enabled
    $c.ForeColor = $(if ($enabled) { $fg } else { $fgDim })
    return $c
}

function New-Radio($text, $x, $y, $w, $checked, $enabled = $true) {
    $r = New-Object System.Windows.Forms.RadioButton
    $r.Text = $text; $r.Location = New-Object System.Drawing.Point($x, $y)
    $r.Size = New-Object System.Drawing.Size($w, 22); $r.Checked = $checked
    $r.Enabled = $enabled
    $r.ForeColor = $(if ($enabled) { $fg } else { $fgDim })
    return $r
}

function New-Btn($text, $x, $y, $w, $h) {
    $b = New-Object System.Windows.Forms.Button
    $b.Text = $text; $b.Location = New-Object System.Drawing.Point($x, $y)
    $b.Size = New-Object System.Drawing.Size($w, $h)
    $b.FlatStyle = 'Flat'; $b.BackColor = $panel; $b.ForeColor = $fg
    $b.FlatAppearance.BorderColor = [System.Drawing.Color]::FromArgb(80, 92, 112)
    return $b
}

$form.Controls.Add((New-Label "Configure builds, install mode, and C++ libraries archive (.7z) beside setup.exe." 15 10 640 20))

# ---- 1. Builds group ---------------------------------------------------------
$varGrp = New-Group '1. Builds to package (wxappcreator.exe + wxappcreator-cli.exe)' 15 36 635 128
$form.Controls.Add($varGrp)

$hx64s = ($HasX64Static  -eq '1')
$hx64d = ($HasX64Dynamic -eq '1')
$hx86s = ($HasX86Static  -eq '1')
$hx86d = ($HasX86Dynamic -eq '1')

$cbX64Static  = New-Check ('x64 Release (Static)'      + $(if ($hx64s) { '' } else { '   [not built yet]' })) 18 24 270 $hx64s $true
$cbX64Dynamic = New-Check ('x64 Release_DLL (Dynamic)' + $(if ($hx64d) { '' } else { '   [not built yet]' })) 18 48 270 $hx64d $true
$cbX86Static  = New-Check ('Win32 Release (Static)'    + $(if ($hx86s) { '' } else { '   [not built]' })) 320 24 290 $hx86s $hx86s
$cbX86Dynamic = New-Check ('Win32 Release_DLL'         + $(if ($hx86d) { '' } else { '   [not built]' })) 320 48 290 $hx86d $hx86d
$cbRunMsbuild = New-Check 'Run MSBuild (x64 Release + Release_DLL) before packaging' 18 76 580 (-not ($hx64s -or $hx64d)) $true
$buildHint    = New-Label '' 18 100 600 20 $warn
if (-not ($hx64s -or $hx64d)) {
    $buildHint.Text = "No x64 Release build found yet; MSBuild checkbox has been enabled for you."
} else {
    $buildHint.ForeColor = $okCol
    $buildHint.Text = "Existing Release builds detected - MSBuild will be skipped unless checked."
}
$varGrp.Controls.AddRange(@($cbX64Static, $cbX64Dynamic, $cbX86Static, $cbX86Dynamic, $cbRunMsbuild, $buildHint))

# ---- 2. Privilege & Installer Behavior --------------------------------------
$privGrp = New-Group '2. Target installation privileges & previous-install handling' 15 172 635 104
$form.Controls.Add($privGrp)

$rbBoth  = New-Radio 'Ask at runtime (Admin -> Program Files   OR   Per-User -> AppData)' 18 22 590 $true
$rbAdmin = New-Radio 'All users only (requires Admin -> Program Files)'                    18 46 300 $false
$rbUser  = New-Radio 'This user only (no Admin -> AppData)'                               330 46 280 $false
$cbNoPrev = New-Check 'Skip previous-install check prompt (silent in-place upgrade)' 18 72 590 $false $true
$privGrp.Controls.AddRange(@($rbBoth, $rbAdmin, $rbUser, $cbNoPrev))

# ---- 3. Libraries Bundler (.7z) ---------------------------------------------
$libGrp = New-Group '3. C++ Libraries archive (wxAppCreator-libs.7z next to setup.exe)' 15 284 635 410
$form.Controls.Add($libGrp)

if ($hasExisting) {
    $info = Get-Item -LiteralPath $existingArchive
    $szMB = [Math]::Round(($info.Length / 1MB), 1)
    $stamp = $info.LastWriteTime.ToString('yyyy-MM-dd HH:mm')
    $existingText = "Already OK - reuse existing $([System.IO.Path]::GetFileName($existingArchive)) ($szMB MB, $stamp) [skip re-packing]"
} else {
    $existingText = "Already OK - reuse existing archive (none found in Output\ yet)"
}

$rbLibsReuse  = New-Radio $existingText 18 22 600 $hasExisting $hasExisting
$rbLibsRepack = New-Radio $(if ($hasExisting) { 'Re-pack selected C++ libraries into a fresh wxAppCreator-libs.7z' } else { 'Pack selected C++ libraries into wxAppCreator-libs.7z' }) 18 46 600 (-not $hasExisting) $true
$rbLibsNone   = New-Radio 'Do not include / reference bundled libraries archive (setup.exe only)' 18 70 600 $false $true
if ($hasExisting) { $rbLibsReuse.ForeColor = $okCol }

$libGrp.Controls.AddRange(@($rbLibsReuse, $rbLibsRepack, $rbLibsNone))

$libGrp.Controls.Add((New-Label 'Libraries root folder:' 18 102 130 20))
$tbLibsRoot = New-Object System.Windows.Forms.TextBox
$tbLibsRoot.Location = New-Object System.Drawing.Point(150, 99)
$tbLibsRoot.Size = New-Object System.Drawing.Size(320, 23)
$tbLibsRoot.BackColor = $panel; $tbLibsRoot.ForeColor = $fg
$tbLibsRoot.Text = $DefaultLibsRoot
$libGrp.Controls.Add($tbLibsRoot)

$btnBrowseLibs = New-Btn 'Browse...' 478 98 74 25
$btnScanLibs   = New-Btn 'Scan'      558 98 60 25
$libGrp.Controls.AddRange(@($btnBrowseLibs, $btnScanLibs))

$clbLibs = New-Object System.Windows.Forms.CheckedListBox
$clbLibs.Location = New-Object System.Drawing.Point(18, 132)
$clbLibs.Size = New-Object System.Drawing.Size(600, 196)
$clbLibs.BackColor = $panel; $clbLibs.ForeColor = $fg
$clbLibs.CheckOnClick = $true
$clbLibs.BorderStyle = 'FixedSingle'
$libGrp.Controls.Add($clbLibs)

$btnAllLibs  = New-Btn 'Select All'  18 336 92 26
$btnNoneLibs = New-Btn 'Select None' 116 336 92 26
$btnRecLibs  = New-Btn 'Recommended' 214 336 105 26
$lblLibCount = New-Label '0 folder(s) selected' 330 341 285 20 $fgDim
$lblLibCount.TextAlign = 'MiddleRight'
$libGrp.Controls.AddRange(@($btnAllLibs, $btnNoneLibs, $btnRecLibs, $lblLibCount))

$cbExcludeInter = New-Check 'Exclude heavy intermediate build dirs (.git, .vs, _build, obj, preBuilds, CMakeFiles)' 18 372 600 $true $true
$libGrp.Controls.Add($cbExcludeInter)

$defaultSkipFolders = @('preBuilds', '_build', '.git', '.vs', 'out', 'tmp', '$RECYCLE.BIN', 'System Volume Information')
$script:SuppressCount = $false

function Update-SelectedCount {
    $lblLibCount.Text = "$($clbLibs.CheckedItems.Count) of $($clbLibs.Items.Count) folder(s) selected"
}

function Populate-LibsList([string]$rootPath) {
    $script:SuppressCount = $true
    try {
        $clbLibs.Items.Clear()
        if ([string]::IsNullOrWhiteSpace($rootPath) -or -not (Test-Path -LiteralPath $rootPath -PathType Container)) {
            return
        }
        $dirs = Get-ChildItem -LiteralPath $rootPath -Directory -ErrorAction SilentlyContinue | Sort-Object Name
        foreach ($d in $dirs) {
            $isChecked = ($defaultSkipFolders -notcontains $d.Name) -and (-not $d.Name.StartsWith('.'))
            [void]$clbLibs.Items.Add($d.Name, $isChecked)
        }
    } finally {
        $script:SuppressCount = $false
        Update-SelectedCount
    }
}

$clbLibs.Add_ItemCheck({
    if (-not $script:SuppressCount -and $form.IsHandleCreated) {
        $form.BeginInvoke([Action]{ Update-SelectedCount }) | Out-Null
    }
})

$btnBrowseLibs.Add_Click({
    $fbd = New-Object System.Windows.Forms.FolderBrowserDialog
    $fbd.Description = 'Select your C++ libraries root folder (e.g. C:\CppLibs)'
    if ($tbLibsRoot.Text -and (Test-Path -LiteralPath $tbLibsRoot.Text -PathType Container)) {
        $fbd.SelectedPath = $tbLibsRoot.Text
    }
    if ($fbd.ShowDialog($form) -eq [System.Windows.Forms.DialogResult]::OK) {
        $tbLibsRoot.Text = $fbd.SelectedPath
        Populate-LibsList $fbd.SelectedPath
    }
})

$btnScanLibs.Add_Click({ Populate-LibsList $tbLibsRoot.Text.Trim() })

$btnAllLibs.Add_Click({
    $script:SuppressCount = $true
    try { for ($i = 0; $i -lt $clbLibs.Items.Count; $i++) { $clbLibs.SetItemChecked($i, $true) } }
    finally { $script:SuppressCount = $false; Update-SelectedCount }
})

$btnNoneLibs.Add_Click({
    $script:SuppressCount = $true
    try { for ($i = 0; $i -lt $clbLibs.Items.Count; $i++) { $clbLibs.SetItemChecked($i, $false) } }
    finally { $script:SuppressCount = $false; Update-SelectedCount }
})

$btnRecLibs.Add_Click({
    $script:SuppressCount = $true
    try {
        for ($i = 0; $i -lt $clbLibs.Items.Count; $i++) {
            $name = [string]$clbLibs.Items[$i]
            $clbLibs.SetItemChecked($i, ($defaultSkipFolders -notcontains $name) -and (-not $name.StartsWith('.')))
        }
    } finally { $script:SuppressCount = $false; Update-SelectedCount }
})

$toggleLibsUi = {
    $pack = $rbLibsRepack.Checked
    $tbLibsRoot.Enabled = $pack; $btnBrowseLibs.Enabled = $pack; $btnScanLibs.Enabled = $pack
    $clbLibs.Enabled = $pack; $btnAllLibs.Enabled = $pack; $btnNoneLibs.Enabled = $pack
    $btnRecLibs.Enabled = $pack; $cbExcludeInter.Enabled = $pack
}
$rbLibsReuse.Add_CheckedChanged($toggleLibsUi)
$rbLibsRepack.Add_CheckedChanged($toggleLibsUi)
$rbLibsNone.Add_CheckedChanged($toggleLibsUi)

if ($DefaultLibsRoot) { Populate-LibsList $DefaultLibsRoot }
&$toggleLibsUi

# ---- Bottom Buttons ----------------------------------------------------------
$btnBuild = New-Btn 'Build Installer' 430 708 125 32
$btnBuild.BackColor = [System.Drawing.Color]::FromArgb(35, 115, 185)
$btnBuild.Font = New-Object System.Drawing.Font('Segoe UI', 9, [System.Drawing.FontStyle]::Bold)
$btnCancel = New-Btn 'Cancel' 565 708 85 32

$form.Controls.AddRange(@($btnBuild, $btnCancel))
$form.AcceptButton = $btnBuild
$form.CancelButton = $btnCancel

$btnCancel.Add_Click({
    $form.DialogResult = [System.Windows.Forms.DialogResult]::Cancel
    $form.Close()
})

$btnBuild.Add_Click({
    if (-not $cbRunMsbuild.Checked -and -not ($cbX64Static.Checked -or $cbX64Dynamic.Checked -or $cbX86Static.Checked -or $cbX86Dynamic.Checked)) {
        [System.Windows.Forms.MessageBox]::Show($form, 'Select at least one build variant (or enable Run MSBuild).', $AppName, 'OK', 'Warning') | Out-Null
        return
    }
    if ($rbLibsRepack.Checked) {
        $lr = $tbLibsRoot.Text.Trim()
        if (-not $lr -or -not (Test-Path -LiteralPath $lr -PathType Container)) {
            [System.Windows.Forms.MessageBox]::Show($form, 'Libraries root folder does not exist. Pick a valid folder or choose Reuse / Do not bundle.', $AppName, 'OK', 'Warning') | Out-Null
            return
        }
        if ($clbLibs.CheckedItems.Count -eq 0) {
            [System.Windows.Forms.MessageBox]::Show($form, 'Select at least one library folder to pack, or choose Reuse / Do not bundle.', $AppName, 'OK', 'Warning') | Out-Null
            return
        }
    }

    $priv = 'both'
    if ($rbAdmin.Checked) { $priv = 'admin' }
    elseif ($rbUser.Checked) { $priv = 'user' }

    $bundle = $(if ($rbLibsNone.Checked) { '0' } else { '1' })
    $reuse  = $(if ($rbLibsReuse.Checked) { '1' } else { '0' })

    $selectedFolders = @()
    foreach ($item in $clbLibs.CheckedItems) { $selectedFolders += [string]$item }

    $lines = @(
        "GUI_X64_STATIC=$(if ($cbX64Static.Checked) { '1' } else { '0' })",
        "GUI_X64_DYNAMIC=$(if ($cbX64Dynamic.Checked) { '1' } else { '0' })",
        "GUI_X86_STATIC=$(if ($cbX86Static.Checked) { '1' } else { '0' })",
        "GUI_X86_DYNAMIC=$(if ($cbX86Dynamic.Checked) { '1' } else { '0' })",
        "GUI_RUN_MSBUILD=$(if ($cbRunMsbuild.Checked) { '1' } else { '0' })",
        "GUI_PRIV=$priv",
        "GUI_NO_PREV=$(if ($cbNoPrev.Checked) { '1' } else { '0' })",
        "GUI_BUNDLE_LIBS=$bundle",
        "GUI_REUSE_LIBS=$reuse",
        "GUI_LIBS_ROOT=$($tbLibsRoot.Text.Trim())",
        "GUI_LIBS_FOLDERS=$($selectedFolders -join ';')",
        "GUI_EXCLUDE_INTERMEDIATE=$(if ($cbExcludeInter.Checked) { '1' } else { '0' })"
    )
    [System.IO.File]::WriteAllLines($OutFile, $lines, [System.Text.Encoding]::UTF8)
    $form.DialogResult = [System.Windows.Forms.DialogResult]::OK
    $form.Close()
})

$res = $form.ShowDialog()
if ($res -eq [System.Windows.Forms.DialogResult]::OK) { exit 0 } else { exit 1 }
