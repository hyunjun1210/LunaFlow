# Builds isolated full and demo directories and portable ZIPs. Never copy the build tree wholesale.
[CmdletBinding()]
param(
    [switch]$SkipBuild,
    [string]$Output = (Join-Path $PSScriptRoot 'dist')
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$root = $PSScriptRoot
$release = Join-Path $root 'build\Release'
if (-not $SkipBuild) {
    & (Join-Path $root 'Build-LunaFlow.ps1') -Configuration Release -Test
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$destination = [IO.Path]::GetFullPath($Output)
$version = (Get-Content -LiteralPath (Join-Path $root 'LunaFlow-Unity\package.json') -Raw | ConvertFrom-Json).version
$common = @(
    'LunaFlowAgent.exe', 'Shaders\Skinned.hlsl',
    'HelpBot\LunaFlow_Help.en.md', 'HelpBot\LunaFlow_Help.ko.md',
    'Fonts\Pretendard-Regular.otf', 'Fonts\Pretendard-SemiBold.otf', 'Fonts\OFL.txt', 'Fonts\VERSION.txt',
    'licenses\Assimp.txt', 'licenses\DearImGui.txt', 'licenses\ImGuizmo.txt', 'licenses\JSON.txt',
    'licenses\Lucide.txt', 'licenses\zlib.txt', 'LunaFlow-Unity\package.json',
    'LunaFlow-Unity\Editor.meta', 'LunaFlow-Unity\Runtime.meta', 'LunaFlow-Unity\Runtime\Format.meta',
    'LunaFlow-Unity\Runtime\Shaders.meta', 'LunaFlow-Unity\Samples~\AnimatedSample\Courier.lunaflow',
    'LunaFlow-Unity\Samples~\AnimatedSample\Wave.lunaflow'
)
# The curated list doubles as the Unity integration contract. Ship each asset with its GUID.
foreach ($asset in @(
    'README.md', 'Editor\EffectBuilder.cs', 'Editor\LunaFlow.UnityImporter.Editor.asmdef',
    'Editor\LunaFlowImporterInspector.cs', 'Editor\LunaFlowProjectImporter.cs',
    'Runtime\LunaFlow.UnityImporter.Runtime.asmdef', 'Runtime\LunaFlowEffect.cs',
    'Runtime\LunaFlowPlayer.cs', 'Runtime\LunaFlowProjectAsset.cs', 'Runtime\Format\MotionSampler.cs',
    'Runtime\Format\ProjectData.cs', 'Runtime\Format\ProjectValidator.cs', 'Runtime\Shaders\LunaFlowParticle.shader'
)) {
    $common += @("LunaFlow-Unity\$asset", "LunaFlow-Unity\$asset.meta")
}
$notices = [ordered]@{
    'clipper\License.txt' = 'Clipper.txt'
    'earcut-hpp\LICENSE' = 'Earcut.txt'
    'openddlparser\LICENSE' = 'OpenDDL.txt'
    'poly2tri\LICENSE' = 'Poly2Tri.txt'
    'pugixml\LICENSE.md' = 'PugiXML.txt'
    'rapidjson\license.txt' = 'RapidJSON.txt'
    'utf8cpp\doc\LICENSE' = 'UTF8-CPP.txt'
    'zip\UNLICENSE' = 'Zip.txt'
    'zlib\LICENSE' = 'zlib-license.txt'
}
function Copy-ReleaseEntry([string]$Source, [string]$Relative, [string]$Folder) {
    $entry = Get-Item -LiteralPath $Source -ErrorAction Stop
    if ($entry.PSIsContainer -or ($entry.Attributes -band [IO.FileAttributes]::ReparsePoint) -or $entry.Length -eq 0) {
        throw "Invalid or empty release input $Relative"
    }
    $target = Join-Path $Folder $Relative
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target))
    [IO.File]::Copy($entry.FullName, $target, $false)
}
$packageNames = @('LunaFlow-Windows', 'LunaFlow-Demo-Windows')
# Only build into a new location. Re-running the packager can never add stale files or erase user projects.
foreach ($name in $packageNames) {
    foreach ($target in @($name, "$name.zip")) {
        if (Test-Path -LiteralPath (Join-Path $destination $target)) {
            throw "$target already exists. Choose a fresh -Output directory."
        }
    }
}
[void][IO.Directory]::CreateDirectory($destination)
foreach ($name in $packageNames) {
    $demo = $name -eq 'LunaFlow-Demo-Windows'
    $folder = Join-Path $destination $name
    $main = if ($demo) { 'LunaFlowDemo.exe' } else { 'LunaFlow.exe' }
    $files = $common + @($main)
    if (-not $demo) { $files += @('Unity\Editor\LunaFlowImport.cs', 'Unity\Runtime\LunaFlowScene.cs') }
    foreach ($file in $files) {
        Copy-ReleaseEntry (Join-Path $release $file) $file $folder
    }
    foreach ($binary in @($main,'LunaFlowAgent.exe')) {
        $info = (Get-Item -LiteralPath (Join-Path $folder $binary)).VersionInfo
        if ($info.ProductVersion -ne $version -or $info.OriginalFilename -ne $binary) {
            throw "Unexpected binary version for $binary. Rebuild Release."
        }
    }
    $package = Get-Content -LiteralPath (Join-Path $folder 'LunaFlow-Unity\package.json') -Raw | ConvertFrom-Json
    if ($package.version -ne $version) { throw 'The built Unity package version does not match.' }
    foreach ($item in $notices.GetEnumerator()) {
        Copy-ReleaseEntry (Join-Path $root ('build\_deps\assimp-src\contrib\' + $item.Key)) ('licenses\' + $item.Value) $folder
    }
    Copy-ReleaseEntry (Join-Path $root 'LunaFlow\THIRD_PARTY_NOTICES.md') 'Third-party notices.md' $folder
    foreach ($guide in @('Start Here.txt','Start Here.ko.txt','Connections.md')) {
        Copy-ReleaseEntry (Join-Path $root "Release\Player\$guide") $guide $folder
    }
    $zip = Join-Path $destination "$name.zip"
    [IO.Compression.ZipFile]::CreateFromDirectory($folder, $zip, [IO.Compression.CompressionLevel]::Optimal, $true)
    $archive = [IO.Compression.ZipFile]::OpenRead($zip)
    try {
        if ($archive.Entries.Count -ne ($files.Count + $notices.Count + 4)) { throw "Unexpected files in $name" }
        foreach ($item in $archive.Entries) {
            $entryPath = $item.FullName.Replace('\','/')
            if (-not $entryPath.StartsWith("$name/") -or $entryPath -match '(?i)settings|\.env$|\.pdb$|\.fbx$|\.dll$|\.ps1$|\.py$|\.log$|\.secret$|/Characters/|/Tracker/|/Tests/') {
                throw "Unexpected package file $entryPath"
            }
            if ($item.Length -le 0) { throw "Empty entry $entryPath" }
        }
    } finally { $archive.Dispose() }
    Write-Host "Verified $name ($version), $($files.Count + $notices.Count + 4) files"
    Get-FileHash -LiteralPath $zip -Algorithm SHA256
}
