# Prepare local SteamPipe preview scripts. Does not sign in, upload, publish, or set any price.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][ValidateSet('full','demo')][string]$Edition,
    [Parameter(Mandatory=$true)][ValidateRange(1,4294967295)][long]$AppID,
    [Parameter(Mandatory=$true)][ValidateRange(1,4294967295)][long]$DepotID,
    [Parameter(Mandatory=$true)][string]$Builds,
    [Parameter(Mandatory=$true)][string]$Output
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$config = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'Launch.json') -Raw | ConvertFrom-Json
$entry = $config.$Edition
$folder = (Resolve-Path -LiteralPath (Join-Path $Builds $entry.folder)).Path
$main = Get-Item -LiteralPath (Join-Path $folder $entry.executable)
if ($main.VersionInfo.ProductVersion -ne $config.version -or $main.VersionInfo.OriginalFilename -ne $entry.executable) {
    throw 'Check the release version and edition before preparing a preview.'
}
$expected = @('LunaFlowAgent.exe', $entry.executable)
$entries = @(Get-ChildItem -LiteralPath $folder -Recurse -Force)
if ((Get-Item -LiteralPath $folder).Attributes -band [IO.FileAttributes]::ReparsePoint -or
    @($entries | Where-Object { $_.Attributes -band [IO.FileAttributes]::ReparsePoint }).Count) {
    throw 'Stage a fresh extraction without links.'
}
$files = @($entries | Where-Object { -not $_.PSIsContainer })
$executables = @($files | Where-Object Extension -eq '.exe' | Select-Object -ExpandProperty Name)
if (Compare-Object -ReferenceObject $expected -DifferenceObject $executables) { throw 'Unexpected executable in selected edition.' }
# A loose project, test script or settings file would otherwise enter the recursive mapping.
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = (Resolve-Path -LiteralPath (Join-Path $Builds ($entry.folder + '.zip'))).Path
$archive = [IO.Compression.ZipFile]::OpenRead($zip)
try {
    $sources = @{}
    foreach ($file in $files) {
        $key = $entry.folder + '/' + $file.FullName.Substring($folder.Length + 1).Replace('\','/')
        $sources.Add($key, $file)
    }
    foreach ($item in $archive.Entries) {
        $key = $item.FullName.Replace('\','/')
        if (-not $sources.ContainsKey($key)) { throw "Missing or duplicate item $key." }
        $file = $sources[$key]
        $stream = $item.Open()
        try { $hash = (Get-FileHash -InputStream $stream -Algorithm SHA256).Hash }
        finally { $stream.Dispose() }
        if ($hash -ne (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash) {
            throw "Re-extract the release archive. Modified file $key."
        }
        $sources.Remove($key)
    }
    if ($sources.Count) { throw 'Unexpected files in content folder. Extract into a clean location.' }
} finally { $archive.Dispose() }
$root = [IO.Path]::GetFullPath($Output)
if (($root + '\').StartsWith($folder + '\',[StringComparison]::OrdinalIgnoreCase)) {
    throw 'Keep preview scripts and output outside the content folder.'
}
if ($folder -match '["\r\n]' -or $root -match '["\r\n]') { throw 'Unexpected path.' }
$preview = Join-Path $root "preview-$Edition-$AppID.vdf"
if (Test-Path -LiteralPath $preview) { throw 'Choose a fresh output directory.' }
$cache = Join-Path $root "logs-$Edition"
[void][IO.Directory]::CreateDirectory($cache)
$vdf = @"
"AppBuild"
{
    "AppID" "$AppID"
    "Desc" "LunaFlow $($config.version) $Edition local preview"
    "Preview" "1"
    "ContentRoot" "$folder"
    "BuildOutput" "$cache"
    "Depots"
    {
        "$DepotID"
        {
            "FileMapping"
            {
                "LocalPath" "*"
                "DepotPath" "."
                "Recursive" "1"
            }
            "FileExclusion" "*.pdb"
            "FileExclusion" "*.log"
            "FileExclusion" "*Settings.json"
            "FileExclusion" "*.local.json"
        }
    }
}
"@
[IO.File]::WriteAllText($preview, $vdf, [Text.UTF8Encoding]::new($false))
Write-Host "Preview only. Use the Steamworks launch executable $($entry.executable)."
Write-Output $preview
