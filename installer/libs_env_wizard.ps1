# Copyright (C) 2026 Fation Coga
# SPDX-License-Identifier: LicenseRef-Proprietary
# This file is part of wxAppCreator (private source; see LICENSE.md).
#
# Interactive C++ Library Environment Variable & Naming Wizard.
# Allows setting per-library env var names by hand, renaming each library (defaulting
# to its folder name), or applying Prefix / Postfix (Suffix) / Both rules across all libs.
# Writes to HKLM (Machine) when -IsAdmin 1 or HKCU (User) when -IsAdmin 0.

[CmdletBinding()]
param(
    [string]$LibsRoot = '',
    [int]$IsAdmin = 0,
    [string]$AppDir = ''
)

Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
[System.Windows.Forms.Application]::EnableVisualStyles()

# Canonical wxAppCreator library catalog matching tools/check_cpp_libs_env.bat
$CanonicalLibs = @(
    @{ Id='wxwidgets';     Env='WXWIN';             Folders=@('wxWidgets','wxWidgets-3.3.3','wxWidgets-3.3.2','wxWidgets-3.2.6'); Subpath='' },
    @{ Id='boost';         Env='VC_BOOST';          Folders=@('boost','boost_1_92_0','boost_1_90_0','boost_1_88_0','boost_1_87_0','boost_1_86_0','boost_1_85_0'); Subpath='' },
    @{ Id='sqlite3';       Env='VC_SQLITE';         Folders=@('SQLite3','sqlite3','sqlite'); Subpath='' },
    @{ Id='sqlite3mc';     Env='VC_SQLITE_3MC';     Folders=@('SQLite3MC','sqlite3mc'); Subpath='' },
    @{ Id='serial';        Env='VC_WJWWOOD_SERIAL'; Folders=@('wjwwood_serial','serial'); Subpath='' },
    @{ Id='lua';           Env='VC_LUA';            Folders=@('libLua\Lua_builder\Builds','libLua\Lua_builder','lua-5.4','lua','libLua'); Subpath='' },
    @{ Id='libsodium';     Env='VC_SODIUM';         Folders=@('libsodium','sodium'); Subpath='' },
    @{ Id='openssl';       Env='VC_OPENSSL';        Folders=@('openssl','OpenSSL'); Subpath='' },
    @{ Id='podofo';        Env='VC_PODOFO';         Folders=@('podofo','PoDoFo'); Subpath='' },
    @{ Id='libusb';        Env='VC_LIBUSB';         Folders=@('libusb'); Subpath='' },
    @{ Id='wxgraph';       Env='VC_WXGRAPH';        Folders=@('wxGraph','wxgraph'); Subpath='' },
    @{ Id='openxlsx';      Env='VC_OPENXLSX';       Folders=@('OpenXLSX','openxlsx','OpenXLSX-NX'); Subpath='' },
    @{ Id='libxls';        Env='VC_LIBXLS';         Folders=@('libxls','xlsreader'); Subpath='' },
    @{ Id='muparser';      Env='VC_MUPARSER';       Folders=@('muparser'); Subpath='' },
    @{ Id='exprtk';        Env='VC_EXPRTK';         Folders=@('exprtk'); Subpath='' },
    @{ Id='eigen';         Env='VC_EIGEN';          Folders=@('eigen','eigen3','eigen-3.4'); Subpath='' },
    @{ Id='zlib';          Env='VC_ZLIB';           Folders=@('zlib'); Subpath='' },
    @{ Id='freetype';      Env='VC_FREETYPE';       Folders=@('freetype'); Subpath='' },
    @{ Id='zstd';          Env='VC_ZSTD';           Folders=@('zstd'); Subpath='' },
    @{ Id='minizip';       Env='VC_MINIZIP';        Folders=@('minizip','minizip-ng'); Subpath='' },
    @{ Id='libpng';        Env='VC_LIBPNG';         Folders=@('libpng'); Subpath='' },
    @{ Id='libjpeg';       Env='VC_LIBJPEG';        Folders=@('libjpeg','libjpeg-turbo','jpeg'); Subpath='' },
    @{ Id='stb';           Env='VC_STB';            Folders=@('stb'); Subpath='' },
    @{ Id='nlohmann_json'; Env='VC_NLOHMANN_JSON';  Folders=@('nlohmann_json','nlohmann-json','json'); Subpath='' },
    @{ Id='yyjson';        Env='VC_YYJSON';         Folders=@('yyjson'); Subpath='' },
    @{ Id='pugixml';       Env='VC_PUGIXML';        Folders=@('pugixml'); Subpath='' },
    @{ Id='capstone';      Env='VC_CAPSTONE';       Folders=@('capstone'); Subpath='' },
    @{ Id='pocketfft';     Env='VC_POCKETFFT';      Folders=@('pocketfft'); Subpath='' },
    @{ Id='spectra';       Env='VC_SPECTRA';        Folders=@('spectra'); Subpath='' },
    @{ Id='glm';           Env='VC_GLM';            Folders=@('glm'); Subpath='' },
    @{ Id='nanomodbus';    Env='VC_NANOMODBUS';     Folders=@('nanomodbus'); Subpath='' },
    @{ Id='libcurl';       Env='VC_CURL';           Folders=@('libcurl','curl'); Subpath='' },
    @{ Id='fmt';           Env='VC_FMT';            Folders=@('fmt'); Subpath='' },
    @{ Id='spdlog';        Env='VC_SPDLOG';         Folders=@('spdlog'); Subpath='' },
    @{ Id='bit7z';         Env='VC_BIT7Z';          Folders=@('bit7z'); Subpath='' },
    @{ Id='taskflow';      Env='VC_TASKFLOW';       Folders=@('taskflow'); Subpath='' },
    @{ Id='onetbb';        Env='VC_TBB';            Folders=@('onetbb','tbb'); Subpath='' },
    @{ Id='abseil';        Env='VC_ABSEIL';         Folders=@('abseil','abseil-cpp'); Subpath='' },
    @{ Id='mimalloc';      Env='VC_MIMALLOC';       Folders=@('mimalloc'); Subpath='' },
    @{ Id='cli11';         Env='VC_CLI11';          Folders=@('cli11','CLI11'); Subpath='' },
    @{ Id='doctest';       Env='VC_DOCTEST';        Folders=@('doctest'); Subpath='' },
    @{ Id='nanobench';     Env='VC_NANOBENCH';      Folders=@('nanobench'); Subpath='' },
    @{ Id='llama_cpp';     Env='VC_LLAMA_CPP';      Folders=@('llama_cpp','llama.cpp'); Subpath='' },
    @{ Id='whisper_cpp';   Env='VC_WHISPER_CPP';    Folders=@('whisper_cpp','whisper.cpp'); Subpath='' },
    @{ Id='onnxruntime';   Env='VC_ONNXRUNTIME';    Folders=@('onnxruntime'); Subpath='' },
    @{ Id='opencv';        Env='VC_OPENCV';         Folders=@('opencv'); Subpath='' },
    @{ Id='hnswlib';       Env='VC_HNSWLIB';        Folders=@('hnswlib'); Subpath='' },
    @{ Id='usearch';       Env='VC_USEARCH';        Folders=@('usearch'); Subpath='' },
    @{ Id='mlpack';        Env='VC_MLPACK';         Folders=@('mlpack'); Subpath='' },
    @{ Id='duckdb';        Env='VC_DUCKDB';         Folders=@('duckdb'); Subpath='' },
    @{ Id='lmdb';          Env='VC_LMDB';           Folders=@('lmdb'); Subpath='' },
    @{ Id='rocksdb';       Env='VC_ROCKSDB';        Folders=@('rocksdb'); Subpath='' },
    @{ Id='protobuf';      Env='VC_PROTOBUF';       Folders=@('protobuf'); Subpath='' },
    @{ Id='flatbuffers';   Env='VC_FLATBUFFERS';    Folders=@('flatbuffers'); Subpath='' },
    @{ Id='tomlplusplus';  Env='VC_TOMLPP';         Folders=@('tomlplusplus','toml++'); Subpath='' },
    @{ Id='yaml_cpp';      Env='VC_YAML_CPP';       Folders=@('yaml_cpp','yaml-cpp'); Subpath='' },
    @{ Id='cpp_httplib';   Env='VC_CPP_HTTPLIB';    Folders=@('cpp_httplib','cpp-httplib'); Subpath='' },
    @{ Id='grpc';          Env='VC_GRPC';           Folders=@('grpc'); Subpath='' },
    @{ Id='nng';           Env='VC_NNG';            Folders=@('nng'); Subpath='' },
    @{ Id='zeromq';        Env='VC_ZEROMQ';         Folders=@('zeromq','libzmq'); Subpath='' },
    @{ Id='ixwebsocket';   Env='VC_IXWEBSOCKET';    Folders=@('ixwebsocket','IXWebSocket'); Subpath='' },
    @{ Id='paho_mqtt';     Env='VC_PAHO_MQTT';      Folders=@('paho_mqtt','paho.mqtt.cpp'); Subpath='' },
    @{ Id='imgui';         Env='VC_IMGUI';          Folders=@('imgui'); Subpath='' },
    @{ Id='sdl3';          Env='VC_SDL3';           Folders=@('sdl3','SDL3'); Subpath='' },
    @{ Id='opencascade';   Env='VC_OPENCASCADE';    Folders=@('opencascade','OCCT'); Subpath='' },
    @{ Id='cgal';          Env='VC_CGAL';           Folders=@('cgal','CGAL'); Subpath='' },
    @{ Id='assimp';        Env='VC_ASSIMP';         Folders=@('assimp'); Subpath='' },
    @{ Id='jolt';          Env='VC_JOLT';           Folders=@('jolt','JoltPhysics'); Subpath='' },
    @{ Id='ceres';         Env='VC_CERES';          Folders=@('ceres','ceres-solver'); Subpath='' },
    @{ Id='nlopt';         Env='VC_NLOPT';          Folders=@('nlopt'); Subpath='' },
    @{ Id='hdf5';          Env='VC_HDF5';           Folders=@('hdf5'); Subpath='' },
    @{ Id='ffmpeg';        Env='VC_FFMPEG';         Folders=@('ffmpeg'); Subpath='' },
    @{ Id='miniaudio';     Env='VC_MINIAUDIO';      Folders=@('miniaudio'); Subpath='' },
    @{ Id='blend2d';       Env='VC_BLEND2D';        Folders=@('blend2d'); Subpath='' },
    @{ Id='skia';          Env='VC_SKIA';           Folders=@('skia'); Subpath='' },
    @{ Id='wasmtime';      Env='VC_WASMTIME';       Folders=@('wasmtime'); Subpath='' },
    @{ Id='treesitter';    Env='VC_TREESITTER';     Folders=@('treesitter','tree-sitter'); Subpath='' },
    @{ Id='asmjit';        Env='VC_ASMJIT';         Folders=@('asmjit'); Subpath='' },
    @{ Id='yara';          Env='VC_YARA';           Folders=@('yara'); Subpath='' },
    @{ Id='llvm';          Env='VC_LLVM';           Folders=@('llvm'); Subpath='' },
    @{ Id='glew';          Env='VC_GLEW';           Folders=@('glew'); Subpath='' },
    @{ Id='freeglut';      Env='VC_FREEGLUT';       Folders=@('freeglut'); Subpath='' },
    @{ Id='glfw';          Env='VC_GLFW';           Folders=@('glfw'); Subpath='' }
)

$SkipScanDirs = @('preBuilds','_build','.git','.vs','out','tmp','$RECYCLE.BIN','System Volume Information')

function ConvertTo-SanitizedEnvToken([string]$name, [bool]$upper) {
    $t = ($name -replace '[^A-Za-z0-9_]', '_')
    if ($upper) { $t = $t.ToUpperInvariant() }
    return $t
}

if ([string]::IsNullOrWhiteSpace($LibsRoot)) {
    foreach ($cand in @(
        $(if ($env:VC_BOOST) { Split-Path -Parent $env:VC_BOOST } else { '' }),
        $(if ($env:WXWIN) { Split-Path -Parent $env:WXWIN } else { '' }),
        'C:\CppLibs',
        'C:\CppLibs'
    )) {
        if ($cand -and (Test-Path -LiteralPath $cand -PathType Container)) { $LibsRoot = $cand; break }
    }
}

$bg     = [System.Drawing.Color]::FromArgb(32, 36, 44)
$panel  = [System.Drawing.Color]::FromArgb(44, 50, 62)
$gridBg = [System.Drawing.Color]::FromArgb(38, 43, 53)
$fg     = [System.Drawing.Color]::FromArgb(232, 236, 242)
$fgDim  = [System.Drawing.Color]::FromArgb(150, 160, 178)
$accent = [System.Drawing.Color]::FromArgb(90, 180, 240)

$form = New-Object System.Windows.Forms.Form
$form.Text = 'wxAppCreator - Library Environment Variables & Naming Setup'
$form.Size = New-Object System.Drawing.Size(1020, 720)
$form.MinimumSize = New-Object System.Drawing.Size(880, 580)
$form.StartPosition = 'CenterScreen'
$form.BackColor = $bg
$form.ForeColor = $fg
$form.Font = New-Object System.Drawing.Font('Segoe UI', 9)

function New-Lbl($text, $x, $y, $w, $h, $color = $fg) {
    $l = New-Object System.Windows.Forms.Label
    $l.Text = $text; $l.Location = New-Object System.Drawing.Point($x, $y)
    $l.Size = New-Object System.Drawing.Size($w, $h); $l.ForeColor = $color
    return $l
}

function New-Btn($text, $x, $y, $w, $h) {
    $b = New-Object System.Windows.Forms.Button
    $b.Text = $text; $b.Location = New-Object System.Drawing.Point($x, $y)
    $b.Size = New-Object System.Drawing.Size($w, $h)
    $b.FlatStyle = 'Flat'; $b.BackColor = $panel; $b.ForeColor = $fg
    $b.FlatAppearance.BorderColor = [System.Drawing.Color]::FromArgb(80, 92, 112)
    return $b
}

$scopeText = $(if ($IsAdmin -eq 1) {
    'Target Scope: System Environment Variables (HKLM - all users)'
} else {
    'Target Scope: User Environment Variables (HKCU - current user, no admin)'
})
$lblScope = New-Lbl $scopeText 16 10 980 20 $accent
$lblScope.Font = New-Object System.Drawing.Font('Segoe UI', 9.5, [System.Drawing.FontStyle]::Bold)
$form.Controls.Add($lblScope)

# ---- Root Path Bar -----------------------------------------------------------
$form.Controls.Add((New-Lbl 'Libraries Root:' 16 38 98 20))
$tbRoot = New-Object System.Windows.Forms.TextBox
$tbRoot.Location = New-Object System.Drawing.Point(116, 35)
$tbRoot.Size = New-Object System.Drawing.Size(690, 23)
$tbRoot.Anchor = 'Top,Left,Right'
$tbRoot.BackColor = $panel; $tbRoot.ForeColor = $fg
$tbRoot.Text = $LibsRoot
$form.Controls.Add($tbRoot)

$btnBrowseRoot = New-Btn 'Browse...' 814 34 86 25
$btnBrowseRoot.Anchor = 'Top,Right'
$btnRescanRoot = New-Btn 'Rescan'    906 34 86 25
$btnRescanRoot.Anchor = 'Top,Right'
$form.Controls.AddRange(@($btnBrowseRoot, $btnRescanRoot))

# ---- Naming Rule GroupBox ----------------------------------------------------
$grpRule = New-Object System.Windows.Forms.GroupBox
$grpRule.Text = 'Environment Variable Naming Rule (or edit any Lib Name / Env Var Name cell directly below)'
$grpRule.Location = New-Object System.Drawing.Point(16, 68)
$grpRule.Size = New-Object System.Drawing.Size(976, 108)
$grpRule.Anchor = 'Top,Left,Right'
$grpRule.ForeColor = $accent
$form.Controls.Add($grpRule)

$rbCanonical = New-Object System.Windows.Forms.RadioButton
$rbCanonical.Text = 'wxAppCreator Canonical (WXWIN, VC_BOOST, ...)'
$rbCanonical.Location = New-Object System.Drawing.Point(14, 22)
$rbCanonical.Size = New-Object System.Drawing.Size(310, 22)
$rbCanonical.ForeColor = $fg; $rbCanonical.Checked = $true

$rbPrefix = New-Object System.Windows.Forms.RadioButton
$rbPrefix.Text = 'Prefix + LibName'
$rbPrefix.Location = New-Object System.Drawing.Point(335, 22)
$rbPrefix.Size = New-Object System.Drawing.Size(140, 22)
$rbPrefix.ForeColor = $fg

$rbPostfix = New-Object System.Windows.Forms.RadioButton
$rbPostfix.Text = 'LibName + Postfix (Suffix)'
$rbPostfix.Location = New-Object System.Drawing.Point(485, 22)
$rbPostfix.Size = New-Object System.Drawing.Size(190, 22)
$rbPostfix.ForeColor = $fg

$rbBoth = New-Object System.Windows.Forms.RadioButton
$rbBoth.Text = 'Both: Prefix + LibName + Postfix'
$rbBoth.Location = New-Object System.Drawing.Point(685, 22)
$rbBoth.Size = New-Object System.Drawing.Size(260, 22)
$rbBoth.ForeColor = $fg

$grpRule.Controls.AddRange(@($rbCanonical, $rbPrefix, $rbPostfix, $rbBoth))

$grpRule.Controls.Add((New-Lbl 'Prefix:' 14 54 48 20))
$tbPrefix = New-Object System.Windows.Forms.TextBox
$tbPrefix.Location = New-Object System.Drawing.Point(64, 51)
$tbPrefix.Size = New-Object System.Drawing.Size(130, 23)
$tbPrefix.BackColor = $panel; $tbPrefix.ForeColor = $fg
$tbPrefix.Text = 'VC_'

$grpRule.Controls.Add((New-Lbl 'Postfix / Suffix:' 208 54 100 20))
$tbPostfix = New-Object System.Windows.Forms.TextBox
$tbPostfix.Location = New-Object System.Drawing.Point(312, 51)
$tbPostfix.Size = New-Object System.Drawing.Size(130, 23)
$tbPostfix.BackColor = $panel; $tbPostfix.ForeColor = $fg
$tbPostfix.Text = '_DIR'

$cbUpper = New-Object System.Windows.Forms.CheckBox
$cbUpper.Text = 'Uppercase Lib Name'
$cbUpper.Location = New-Object System.Drawing.Point(458, 53)
$cbUpper.Size = New-Object System.Drawing.Size(150, 22)
$cbUpper.ForeColor = $fg; $cbUpper.Checked = $true

$cbSyncOnLibEdit = New-Object System.Windows.Forms.CheckBox
$cbSyncOnLibEdit.Text = 'Auto-update Env Var when Lib Name edits'
$cbSyncOnLibEdit.Location = New-Object System.Drawing.Point(615, 53)
$cbSyncOnLibEdit.Size = New-Object System.Drawing.Size(270, 22)
$cbSyncOnLibEdit.ForeColor = $fg; $cbSyncOnLibEdit.Checked = $true

$lblPreview = New-Lbl 'Preview: WXWIN / VC_<LIB>' 14 82 770 20 $fgDim
$btnApplyRule = New-Btn 'Apply Rule to All Rows' 802 74 160 26
$btnApplyRule.Anchor = 'Top,Right'

$grpRule.Controls.AddRange(@($tbPrefix, $tbPostfix, $cbUpper, $cbSyncOnLibEdit, $lblPreview, $btnApplyRule))

# ---- DataGridView ------------------------------------------------------------
$dgv = New-Object System.Windows.Forms.DataGridView
$dgv.Location = New-Object System.Drawing.Point(16, 184)
$dgv.Size = New-Object System.Drawing.Size(976, 425)
$dgv.Anchor = 'Top,Bottom,Left,Right'
$dgv.BackgroundColor = $gridBg
$dgv.GridColor = [System.Drawing.Color]::FromArgb(62, 70, 86)
$dgv.BorderStyle = 'FixedSingle'
$dgv.AllowUserToAddRows = $false
$dgv.AllowUserToDeleteRows = $false
$dgv.RowHeadersVisible = $false
$dgv.SelectionMode = 'CellSelect'
$dgv.EnableHeadersVisualStyles = $false
$dgv.ColumnHeadersDefaultCellStyle.BackColor = $panel
$dgv.ColumnHeadersDefaultCellStyle.ForeColor = $fg
$dgv.ColumnHeadersDefaultCellStyle.Font = New-Object System.Drawing.Font('Segoe UI', 9, [System.Drawing.FontStyle]::Bold)
$dgv.DefaultCellStyle.BackColor = $gridBg
$dgv.DefaultCellStyle.ForeColor = $fg
$dgv.DefaultCellStyle.SelectionBackColor = [System.Drawing.Color]::FromArgb(55, 95, 145)
$dgv.DefaultCellStyle.SelectionForeColor = [System.Drawing.Color]::White

$colSet = New-Object System.Windows.Forms.DataGridViewCheckBoxColumn
$colSet.Name = 'Set'; $colSet.HeaderText = 'Set'; $colSet.Width = 44

$colFolder = New-Object System.Windows.Forms.DataGridViewTextBoxColumn
$colFolder.Name = 'Folder'; $colFolder.HeaderText = 'Detected Folder'; $colFolder.Width = 175; $colFolder.ReadOnly = $true

$colLibName = New-Object System.Windows.Forms.DataGridViewTextBoxColumn
$colLibName.Name = 'LibName'; $colLibName.HeaderText = 'Lib Name (editable)'; $colLibName.Width = 160

$colEnvVar = New-Object System.Windows.Forms.DataGridViewTextBoxColumn
$colEnvVar.Name = 'EnvVar'; $colEnvVar.HeaderText = 'Env Variable Name (editable)'; $colEnvVar.Width = 205

$colPath = New-Object System.Windows.Forms.DataGridViewTextBoxColumn
$colPath.Name = 'TargetPath'; $colPath.HeaderText = 'Target Path (editable)'; $colPath.Width = 250

$colStatus = New-Object System.Windows.Forms.DataGridViewTextBoxColumn
$colStatus.Name = 'Status'; $colStatus.HeaderText = 'Disk / Current Env'; $colStatus.Width = 138; $colStatus.ReadOnly = $true

# Hidden metadata columns via Tag on row
foreach ($col in @($colSet, $colFolder, $colLibName, $colEnvVar, $colPath, $colStatus)) {
    [void]$dgv.Columns.Add($col)
}
$form.Controls.Add($dgv)

# ---- Footer Controls ---------------------------------------------------------
$btnCheckFound = New-Btn 'Check Found'  16 620 96 28
$btnCheckAll   = New-Btn 'Check All'   118 620 84 28
$btnUncheckAll = New-Btn 'Uncheck All' 208 620 90 28
$btnAddRow     = New-Btn '+ Add Row'   304 620 88 28
$btnCheckFound.Anchor = 'Bottom,Left'; $btnCheckAll.Anchor = 'Bottom,Left'
$btnUncheckAll.Anchor = 'Bottom,Left'; $btnAddRow.Anchor = 'Bottom,Left'

$cbShowMissing = New-Object System.Windows.Forms.CheckBox
$cbShowMissing.Text = 'Show canonical libs not yet on disk'
$cbShowMissing.Location = New-Object System.Drawing.Point(404, 624)
$cbShowMissing.Size = New-Object System.Drawing.Size(235, 22)
$cbShowMissing.ForeColor = $fgDim; $cbShowMissing.Checked = $false
$cbShowMissing.Anchor = 'Bottom,Left'

$btnSave = New-Btn 'Apply && Save Env Vars' 690 618 190 32
$btnSave.BackColor = [System.Drawing.Color]::FromArgb(35, 118, 190)
$btnSave.Font = New-Object System.Drawing.Font('Segoe UI', 9, [System.Drawing.FontStyle]::Bold)
$btnSave.Anchor = 'Bottom,Right'

$btnSkip = New-Btn 'Skip' 890 618 102 32
$btnSkip.Anchor = 'Bottom,Right'

$form.Controls.AddRange(@($btnCheckFound, $btnCheckAll, $btnUncheckAll, $btnAddRow, $cbShowMissing, $btnSave, $btnSkip))

$script:SuppressGridEvents = $false
$script:EnvScope = $(if ($IsAdmin -eq 1) { [System.EnvironmentVariableTarget]::Machine } else { [System.EnvironmentVariableTarget]::User })

function Compute-EnvVarName([string]$libName, [string]$canonicalEnv) {
    if ($rbCanonical.Checked) {
        if ($canonicalEnv) { return $canonicalEnv }
        $tok = ConvertTo-SanitizedEnvToken $libName $cbUpper.Checked
        return "VC_$tok"
    }
    $tok = ConvertTo-SanitizedEnvToken $libName $cbUpper.Checked
    $pre = $tbPrefix.Text.Trim()
    $post = $tbPostfix.Text.Trim()
    if ($rbPrefix.Checked) { return "$pre$tok" }
    if ($rbPostfix.Checked) { return "$tok$post" }
    return "$pre$tok$post"
}

function Update-RulePreview {
    $sample = 'fmt'
    $ex = Compute-EnvVarName $sample 'VC_FMT'
    $tbPrefix.Enabled  = ($rbPrefix.Checked -or $rbBoth.Checked)
    $tbPostfix.Enabled = ($rbPostfix.Checked -or $rbBoth.Checked)
    if ($rbCanonical.Checked) {
        $lblPreview.Text = "Preview: Canonical names (WXWIN, VC_BOOST, VC_FMT) and VC_<LibName> for extra folders."
    } else {
        $lblPreview.Text = "Preview for folder '$sample':   $ex"
    }
}

function Apply-NamingRuleToAll {
    $script:SuppressGridEvents = $true
    try {
        foreach ($row in $dgv.Rows) {
            $libName = [string]$row.Cells['LibName'].Value
            $canon   = [string]$row.Tag
            if (-not [string]::IsNullOrWhiteSpace($libName)) {
                $row.Cells['EnvVar'].Value = Compute-EnvVarName $libName $canon
            }
        }
    } finally {
        $script:SuppressGridEvents = $false
    }
}

function Rebuild-Grid {
    $script:SuppressGridEvents = $true
    $dgv.Rows.Clear()
    $root = $tbRoot.Text.Trim()
    $matchedTopDirs = New-Object System.Collections.Generic.HashSet[string]([System.StringComparer]::OrdinalIgnoreCase)

    foreach ($lib in $CanonicalLibs) {
        $foundRel = ''
        $foundPath = ''
        if ($root -and (Test-Path -LiteralPath $root -PathType Container)) {
            foreach ($cand in $lib.Folders) {
                $p = Join-Path $root $cand
                if (Test-Path -LiteralPath $p -PathType Container) {
                    $foundRel = $cand
                    $foundPath = $p
                    $topName = ($cand -split '[\\/]')[0]
                    [void]$matchedTopDirs.Add($topName)
                    break
                }
            }
        }
        if (-not $foundPath -and -not $cbShowMissing.Checked) { continue }

        $folderLabel = $(if ($foundRel) { $foundRel } else { '(not on disk)' })
        # Default Lib Name to the actual folder name on disk (or canonical folder name)
        $defaultLibName = $(if ($foundRel) { Split-Path -Leaf $foundRel } else { $lib.Folders[0] })
        $envName = Compute-EnvVarName $defaultLibName $lib.Env
        $curVal = [Environment]::GetEnvironmentVariable($envName, $script:EnvScope)
        $status = $(if ($foundPath) {
            $(if ($curVal) { "On disk (set)" } else { "On disk (unset)" })
        } else {
            'Not present'
        })
        $targetVal = $(if ($foundPath) { $foundPath } elseif ($root) { Join-Path $root $lib.Folders[0] } else { '' })

        $idx = $dgv.Rows.Add(($foundPath -ne ''), $folderLabel, $defaultLibName, $envName, $targetVal, $status)
        $dgv.Rows[$idx].Tag = $lib.Env
    }

    # Add extra folders present directly inside $root
    if ($root -and (Test-Path -LiteralPath $root -PathType Container)) {
        $dirs = Get-ChildItem -LiteralPath $root -Directory -ErrorAction SilentlyContinue | Sort-Object Name
        foreach ($d in $dirs) {
            if ($SkipScanDirs -contains $d.Name -or $d.Name.StartsWith('.')) { continue }
            if ($matchedTopDirs.Contains($d.Name)) { continue }
            $envName = Compute-EnvVarName $d.Name ''
            $curVal = [Environment]::GetEnvironmentVariable($envName, $script:EnvScope)
            $status = $(if ($curVal) { "Extra folder (set)" } else { "Extra folder (unset)" })
            $idx = $dgv.Rows.Add($true, $d.Name, $d.Name, $envName, $d.FullName, $status)
            $dgv.Rows[$idx].Tag = ''
        }
    }
    $script:SuppressGridEvents = $false
}

$dgv.Add_CellValueChanged({
    param($s, $e)
    if ($script:SuppressGridEvents -or $e.RowIndex -lt 0) { return }
    $colName = $dgv.Columns[$e.ColumnIndex].Name
    if ($colName -eq 'LibName' -and $cbSyncOnLibEdit.Checked) {
        $row = $dgv.Rows[$e.RowIndex]
        $libName = [string]$row.Cells['LibName'].Value
        if (-not [string]::IsNullOrWhiteSpace($libName)) {
            $script:SuppressGridEvents = $true
            try {
                # When editing LibName after choosing a custom name, apply current prefix/postfix rule
                $canon = [string]$row.Tag
                if ($rbCanonical.Checked) {
                    $tok = ConvertTo-SanitizedEnvToken $libName $cbUpper.Checked
                    $row.Cells['EnvVar'].Value = $(if ($canon -and $libName -eq (Split-Path -Leaf ([string]$row.Cells['Folder'].Value))) { $canon } else { "VC_$tok" })
                } else {
                    $row.Cells['EnvVar'].Value = Compute-EnvVarName $libName $canon
                }
            } finally {
                $script:SuppressGridEvents = $false
            }
        }
    }
})

foreach ($ctrl in @($rbCanonical, $rbPrefix, $rbPostfix, $rbBoth, $cbUpper)) {
    $ctrl.Add_CheckedChanged({ Update-RulePreview })
}
$tbPrefix.Add_TextChanged({ Update-RulePreview })
$tbPostfix.Add_TextChanged({ Update-RulePreview })

$btnApplyRule.Add_Click({
    Apply-NamingRuleToAll
})

$btnBrowseRoot.Add_Click({
    $fbd = New-Object System.Windows.Forms.FolderBrowserDialog
    $fbd.Description = 'Select C++ libraries root folder'
    if ($tbRoot.Text -and (Test-Path -LiteralPath $tbRoot.Text -PathType Container)) { $fbd.SelectedPath = $tbRoot.Text }
    if ($fbd.ShowDialog($form) -eq [System.Windows.Forms.DialogResult]::OK) {
        $tbRoot.Text = $fbd.SelectedPath
        Rebuild-Grid
    }
})

$btnRescanRoot.Add_Click({ Rebuild-Grid })
$cbShowMissing.Add_CheckedChanged({ Rebuild-Grid })

$btnCheckFound.Add_Click({
    foreach ($row in $dgv.Rows) {
        $st = [string]$row.Cells['Status'].Value
        $row.Cells['Set'].Value = (-not $st.StartsWith('Not present'))
    }
})
$btnCheckAll.Add_Click({
    foreach ($row in $dgv.Rows) { $row.Cells['Set'].Value = $true }
})
$btnUncheckAll.Add_Click({
    foreach ($row in $dgv.Rows) { $row.Cells['Set'].Value = $false }
})
$btnAddRow.Add_Click({
    $script:SuppressGridEvents = $true
    $idx = $dgv.Rows.Add($true, '(custom)', 'MyLib', (Compute-EnvVarName 'MyLib' ''), $tbRoot.Text.Trim(), 'Custom')
    $dgv.Rows[$idx].Tag = ''
    $script:SuppressGridEvents = $false
})

$btnSkip.Add_Click({
    $form.DialogResult = [System.Windows.Forms.DialogResult]::Cancel
    $form.Close()
})

$btnSave.Add_Click({
    $dgv.EndEdit() | Out-Null
    $saved = 0
    $errors = @()
    foreach ($row in $dgv.Rows) {
        if (-not [bool]$row.Cells['Set'].Value) { continue }
        $varName = ([string]$row.Cells['EnvVar'].Value).Trim()
        $valPath = ([string]$row.Cells['TargetPath'].Value).Trim()
        if ([string]::IsNullOrWhiteSpace($varName) -or [string]::IsNullOrWhiteSpace($valPath)) { continue }
        try {
            [Environment]::SetEnvironmentVariable($varName, $valPath, $script:EnvScope)
            $saved++
        } catch {
            $errors += "$varName : $_"
        }
    }

    # Update wxAppCreator.cfg with libs_root if AppDir was given
    $root = $tbRoot.Text.Trim()
    if ($AppDir -and $root) {
        $cfgPath = Join-Path $AppDir 'wxAppCreator.cfg'
        $lines = @()
        if (Test-Path -LiteralPath $cfgPath) {
            $lines = Get-Content -LiteralPath $cfgPath -ErrorAction SilentlyContinue | Where-Object { $_ -notmatch '^libs_root=' }
        }
        $lines += "libs_root=$root"
        try {
            $utf8NoBom = New-Object System.Text.UTF8Encoding($false)
            [System.IO.File]::WriteAllLines($cfgPath, $lines, $utf8NoBom)
        } catch {}
    }

    if ($errors.Count -gt 0) {
        [System.Windows.Forms.MessageBox]::Show($form,
            "Saved $saved variable(s), but encountered $($errors.Count) error(s):`n`n" + ($errors -join "`n"),
            'Environment Variables', 'OK', 'Warning') | Out-Null
    } else {
        [System.Windows.Forms.MessageBox]::Show($form,
            "Saved $saved environment variable(s) into $($script:EnvScope) scope.`nNew terminals and wxAppCreator will use them immediately.",
            'Environment Variables', 'OK', 'Information') | Out-Null
        $form.DialogResult = [System.Windows.Forms.DialogResult]::OK
        $form.Close()
    }
})

Update-RulePreview
Rebuild-Grid
[void]$form.ShowDialog()
exit 0
