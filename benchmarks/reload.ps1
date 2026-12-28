# Developer PowerShell 7, from the repository root. Writes only to a fresh scratch tree.
param([string]$Editor = 'build/editor/olivia_editor.exe')
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$work = Join-Path ([IO.Path]::GetTempPath()) "Olivia-$([guid]::NewGuid())"
$build = "$work/build"
New-Item -ItemType Directory $work | Out-Null
Copy-Item examples/minimal_game "$work/sample" -Recurse
$source = "$work/sample/game.c"
$original = [IO.File]::ReadAllText($source)
"Scratch project and logs in $work"
cmake -S "$work/sample" -B $build -G Ninja "-DOLIVIA_ROOT=$pwd" -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=RelWithDebInfo -DOLIVIA_BUILD_EDITOR=ON
cmake --build $build --target olivia_module

Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class OliviaWindow {
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr window, int message, int key, int data);
}
"@

function Send-OliviaEvent($message, $key, $data = 0) {
    if (!$window -or ![OliviaWindow]::PostMessage($window, $message, $key, $data)) {
        throw "Could not post event to editor"
    }
}

function Switch-OliviaMode {
    Send-OliviaEvent 256 116
    Start-Sleep -Milliseconds 45
    Send-OliviaEvent 256 116 1073741824
    Start-Sleep -Milliseconds 45
    Send-OliviaEvent 257 116
}

function Wait-OliviaLog([string]$pattern) {
    for ($i = 0; $i -lt 100; ++$i) {
        $read = $process.StandardError.ReadLineAsync()
        if (!$read.Wait(7000) -or $null -eq $read.Result) { break }
        $line = $read.Result
        Add-Content $log $line
        if ($line -match $pattern) { return $line }
    }
    throw "Missing $pattern in $log"
}

foreach ($trial in 1..5) {
    $log = "$work/stderr$trial.txt"
    $output = "$work/stdout$trial.txt"
    $info = [Diagnostics.ProcessStartInfo]::new((Resolve-Path $Editor).Path, "`"$build`"")
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $info.RedirectStandardError = $info.RedirectStandardOutput = $true
    $process = [Diagnostics.Process]::Start($info)
    $trace = $process.StandardOutput.ReadToEndAsync()
    try {
        Wait-OliviaLog 'Opened Edit'
        $process.Refresh()
        $window = $process.MainWindowHandle
        Send-OliviaEvent 513 1 (480 + 270 * 65536)
        Send-OliviaEvent 512 1 (180 + 270 * 65536)
        Send-OliviaEvent 514 0 (180 + 270 * 65536)
        $drag = Wait-OliviaLog 'Input Edit x=-0\.6'
        $drag
        Switch-OliviaMode
        Wait-OliviaLog 'Input Play x=-0\.6'
        Send-OliviaEvent 256 39
        Start-Sleep -Milliseconds 100
        [IO.File]::WriteAllText($source, $original.Replace('speed = 1', 'speed = 2'))
        $saved = [Diagnostics.Stopwatch]::GetTimestamp() / [Diagnostics.Stopwatch]::Frequency
        $reload = Wait-OliviaLog 'Reloaded Play'
        $reload
        if ($reload -notmatch 'end_s=([0-9.]+)') { throw $reload }
        $end = [double]$Matches[1]
        Start-Sleep -Milliseconds 70
        Send-OliviaEvent 257 39
        Send-OliviaEvent 514 0
        $moving = Wait-OliviaLog 'Input Play'
        $moving
        $x = [double]$reload.Split(' ')[2].Substring(2)
        $nextX = [double]$moving.Split(' ')[2].Substring(2)
        $nextTime = [double]$moving.Split(' ')[4].Substring(6)
        $rate = ($nextX - $x) / ($nextTime - $end)
        if ($x -ge 0 -or $x -le -0.62 -or $rate -lt 1.35 -or $rate -gt 2.3) {
            throw "Unexpected position or speed after reload: $x, $rate"
        }
        if ($trial -eq 5) {
            [IO.File]::WriteAllText($source, $original)
            Wait-OliviaLog 'Reloaded Play'
            foreach ($case in @(
                @('broken C', 'Build failed'),
                @($original.Replace('olivia_query(', 'missing_query('), 'Cannot load module'),
                @($original.Replace('.abi = OLIVIA_ABI', '.abi = 99'), 'Rejected module'),
                @($original.Replace('.layout = 1', '.layout = 2'), 'Layout changed')
            )) {
                [IO.File]::WriteAllText($source, $case[0])
                Wait-OliviaLog $case[1]
                Send-OliviaEvent 514 0
                $continuing = Wait-OliviaLog 'Input Play'
                if ($continuing.Split(' ')[2] -ne $moving.Split(' ')[2]) { throw $continuing }
                $continuing
            }
        }
        Switch-OliviaMode
        $restored = Wait-OliviaLog 'Input Edit'
        if ($restored.Split(' ')[2] -ne $drag.Split(' ')[2]) { throw $restored }
        $restored
        if ($trial -eq 5) {
            Wait-OliviaLog 'Reloaded Edit'
            Switch-OliviaMode
            Wait-OliviaLog 'Input Play x=-0\.6'
        }
        $peak = $process.PeakWorkingSet64
        Send-OliviaEvent 16 0
        if (!$process.WaitForExit(10000) -or $process.ExitCode) { throw 'Editor failed' }
        $trace.Result | Set-Content $output
        $process.StandardError.ReadToEnd() | Add-Content $log
        if (Select-String 'Skipped presentation' $log) { throw 'Invalid presentation' }
        $last = 0
        $max = 0
        foreach ($line in Get-Content $output) {
            if ($line -match '^present_s=(.*)') {
                $now = [double]$Matches[1]
                if ($last -and $now -ge $saved -and $now -le $end) {
                    $max = [Math]::Max([double]$max, $now - $last)
                }
                $last = $now
            }
        }
        if (!$max) { throw 'Missing benchmark trace. Enable OLIVIA_BENCHMARK.' }
        "trial=$trial latency_ms=$([math]::Round(($end-$saved)*1000,4)) longest_ms=$([math]::Round($max*1000,4)) peak_bytes=$peak"
    } finally {
        if (!$process.HasExited) { $process.CloseMainWindow() | Out-Null }
    }
    [IO.File]::WriteAllText($source, $original)
    cmake --build $build --target olivia_module
}
