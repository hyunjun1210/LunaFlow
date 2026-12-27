# Run after Package-LunaFlow.ps1. Tests a fresh extraction, including Unicode paths and stdio.
param([Parameter(Mandatory=$true)][string]$Builds)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
Add-Type -AssemblyName System.IO.Compression.FileSystem
if (-not ('LunaWindowSmoke' -as [type])) {
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class LunaWindowSmoke {
    private delegate bool EnumProc(IntPtr window,IntPtr data);
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc proc,IntPtr data);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr win,out int id);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr win,StringBuilder s,int cap);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetWindowText(IntPtr win,StringBuilder s,int cap);
    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr win,uint m,IntPtr a,IntPtr b);
    public static string Check(int id,bool quit) {
        string title="";
        EnumWindows((w,x)=>{
           int p=0; GetWindowThreadProcessId(w,out p);
           if(p!=id)return true;
           StringBuilder name=new StringBuilder(512);
           GetClassName(w,name,512);
           if(name.ToString()!="LunaFlowDX11")return true;
           var caption=new StringBuilder(512);GetWindowText(w,caption,512);title=caption.ToString();
           if(quit)PostMessage(w,0x10,IntPtr.Zero,IntPtr.Zero);
           return false;
        },IntPtr.Zero);
        return title;
    }
}
'@
}

function Invoke-EditorSmoke([string]$Folder, [string]$Exe, [string]$Name, [string]$Suffix) {
    $start = @{FilePath=(Join-Path $Folder $Exe); WorkingDirectory=$PSScriptRoot; WindowStyle='Hidden'; PassThru=$true}
    if ($Name) {
        $sample = Join-Path $Folder "LunaFlow-Unity\Samples~\AnimatedSample\$Name"
        $start.ArgumentList = '--project "' + $sample + '"'
    }
    $process = Start-Process @start
    try {
        $elapsed = [Diagnostics.Stopwatch]::StartNew()
        do {
            Start-Sleep -Milliseconds 250
            if ($process.HasExited) { throw "Early exit from $Exe ($($process.ExitCode))" }
            $caption = [LunaWindowSmoke]::Check($process.Id,$false)
            $ready = $caption.EndsWith($Suffix) -and $caption.StartsWith($Name)
        } while (-not $ready -and $elapsed.Elapsed.TotalSeconds -lt 45)
        if (-not $ready) { throw "Expected $Name and $Suffix, got $caption" }
        Start-Sleep -Milliseconds 300
        [void][LunaWindowSmoke]::Check($process.Id,$true)
        if (-not $process.WaitForExit(12000)) { throw "Close timed out for $caption" }
        if ($process.ExitCode -ne 0) { throw "Exit $($process.ExitCode) for $caption" }
        Write-Host "PASS [$caption] opened and closed normally"
    } finally {
        if (-not $process.HasExited) { $process.Kill(); [void]$process.WaitForExit(5000) }
        $process.Dispose()
    }
}
$root = (Resolve-Path -LiteralPath $Builds).Path
$unicodeFolder = -join ([char[]](0xc124,0xce58,0x20,0xd655,0xc778))
$test = Join-Path $PSScriptRoot ('..\build\package-test\' + [guid]::NewGuid().ToString('N') + '\' + $unicodeFolder)
[void][IO.Directory]::CreateDirectory($test)
foreach ($name in @('LunaFlow-Windows','LunaFlow-Demo-Windows')) {
    $demo = $name.Contains('Demo')
    $exe = if ($demo) { 'LunaFlowDemo.exe' } else { 'LunaFlow.exe' }
    $other = if ($demo) { 'LunaFlow.exe' } else { 'LunaFlowDemo.exe' }
    $suffix = if ($demo) { '  -  LunaFlow Demo' } else { '  -  LunaFlow' }
    $zip = Join-Path $root "$name.zip"
    $archive = [IO.Compression.ZipFile]::OpenRead($zip)
    try {
        foreach ($entry in $archive.Entries) {
            $safe = $entry.FullName.Replace('\','/')
            if (-not $safe.StartsWith("$name/") -or $safe.Contains('..') -or $safe.Contains(':')) { throw "Invalid entry $safe" }
        }
    } finally { $archive.Dispose() }
    [IO.Compression.ZipFile]::ExtractToDirectory($zip, $test)
    $folder = Join-Path $test $name
    if (Test-Path -LiteralPath (Join-Path $folder $other)) { throw 'Wrong edition in archive' }
    $manifest = @(Get-ChildItem -LiteralPath $folder -File -Recurse | Get-FileHash -Algorithm SHA256)
    foreach ($sample in @('', 'Courier.lunaflow', 'Wave.lunaflow')) {
        Invoke-EditorSmoke $folder $exe $sample $suffix
    }
    $worker = Join-Path $folder 'LunaFlowAgent.exe'
    $lines = @(
        '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-11-25","capabilities":{}}}',
        '{"jsonrpc":"2.0","method":"notifications/initialized"}',
        '{"jsonrpc":"2.0","id":2,"method":"tools/list"}'
    )
    $response = @($lines | & $worker --mcp)
    if ($LASTEXITCODE -ne 0 -or $response.Count -ne 2 -or ($response[1] | ConvertFrom-Json).result.tools.Count -ne 5) {
        throw 'Packaged MCP discovery failed.'
    }
    $now = @(Get-ChildItem -LiteralPath $folder -File -Recurse | Get-FileHash -Algorithm SHA256)
    if (Compare-Object -ReferenceObject $manifest -DifferenceObject $now -Property Path,Hash) { throw 'The editor changed its installation folder.' }
    Write-Host "PASS $name stdio and read-only installation check"
}
