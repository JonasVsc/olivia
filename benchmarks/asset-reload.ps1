# Developer PowerShell 7 at the repository root, with Blender 5.3 on PATH.
param([string]$Blender = 'blender')
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
if ($env:VK_INSTANCE_LAYERS) { throw 'Disable diagnostic layers before timing' }
$root = New-Item -ItemType Directory "build/008/measure/$([guid]::NewGuid())"
"Results in $root"
git archive -o "$root/base.zip" eca6db1
Expand-Archive "$root/base.zip" "$root/base"
New-Item -ItemType Directory "$root/current" | Out-Null
Copy-Item benchmarks,cmake,examples,include,src,tools "$root/current" -Recurse

foreach ($version in 'base','current') {
    # Use the same 60 warm-up and 300 measured Edit frames in both hosts.
    # Signal readiness after the last sample so input cannot affect them.
    $src = "$root/$version"
    $main = "$src/src/editor/main.c"
    $probe = @'
trace[samples++] = end;
            if (samples <= 360 && benchmark_record(start_s, end, graphics_wait_s)) {
                fputs("Measured Edit\n", stderr);
            }
'@
    $text = [IO.File]::ReadAllText($main)
    if (!$text.Contains('trace[samples++] = end;')) { throw "Missing editor trace in $main" }
    [IO.File]::WriteAllText($main, '#include "../../benchmarks/benchmark.h"' + [Environment]::NewLine +
        $text.Replace('trace[samples++] = end;', $probe))
    $viewer = "$src/examples/mesh_viewer"
    Add-Content "$viewer/CMakeLists.txt" 'target_sources(olivia_editor PRIVATE "${OLIVIA_ROOT}/benchmarks/benchmark.c")'
    foreach ($scene in 'marker','reference') {
        $tree = "$root/$version-$scene"
        $pbr = if ($scene -eq 'marker') { 'OFF' } else { 'ON' }
        cmake -S $viewer -B $tree -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=RelWithDebInfo @(
            '-DBUILD_TESTING=OFF', '-DOLIVIA_BUILD_EDITOR=ON', '-DOLIVIA_BENCHMARK=ON', "-DVIEWER_PBR=$pbr"
        ) | Out-Null
        cmake --build $tree --parallel 8 --verbose | Set-Content "$tree/build.log"
        cmake --build $tree --parallel 8
    }
}

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class OliviaAssetWindow {
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr window, int message, int key, int data);
}
'@
function Send-ViewerEvent($message, $key) {
    if (!$window -or ![OliviaAssetWindow]::PostMessage($window, $message, $key, 0)) {
        throw 'Cannot post event to editor'
    }
}

function Wait-ViewerLog($prefix) {
    do {
        $read = $process.StandardError.ReadLineAsync()
        if (!$read.Wait(10000) -or $null -eq $read.Result) { throw "Missing $prefix in $log" }
        Add-Content $log $read.Result
        if ($read.Result -match 'Skipped presentation') { throw "Skipped frame in $log" }
    } until ($read.Result.StartsWith($prefix))
    return $read.Result
}

function Measure-Export($edit) {
    $output = & $Blender --background --factory-startup "$viewer/$scene.blend" --python-exit-code 1 --python tests/blender.py -- $edit
    $output | Set-Content "$tree/$round-$edit.log"
    if (($output -join ' ') -notmatch "OLIVIA_EXPORT edit=$edit export_ms=([\d.]+) published_s=([\d.]+)") {
        throw "Missing publication timestamp for $edit"
    }
    $export = $Matches[1]
    $published = [double]$Matches[2]
    $line = Wait-ViewerLog 'Asset Play'
    if (!$line.Contains($pose) -or $line -notmatch 'end_s=([\d.]+) swap_ms=([\d.]+) prepare_ms=([\d.]+)') {
        throw "Pose or timing mismatch for $pose in $line"
    }
    $end = [double]$Matches[1]
    $process.Refresh()
    $bytes = [IO.File]::ReadAllBytes($binary)
    if ($edit -eq 'short') {
        foreach ($i in 19,20,30,31) {
            if ([BitConverter]::ToSingle($bytes, 20 + 12*$i) -ne [float]0.10) { throw 'Tab mismatch' }
        }
    } else {
        # Third draw roughness, then first texel after four draws and two maps.
        $draws = 28 + 32*6433
        $pixel = $draws + 4*40 + 2*20
        if ([BitConverter]::ToSingle($bytes, $draws + 2*40 + 36) -ne 0.75 -or
            ($bytes[$pixel+1] -gt $bytes[$pixel]) -ne ($edit -eq 'green')) { throw 'Material mismatch' }
    }
    [pscustomobject]@{
        round=$round; scene=$scene; edit=$edit; export_ms=$export; prepare_ms=$Matches[3]; swap_ms=$Matches[2]
        latency_ms=[math]::Round(($end - $published)*1000,4); longest_ms=0; peak_bytes=$process.PeakWorkingSet64
        published_s=$published; end_s=$end
    }
}

$viewer = "$root/current/examples/mesh_viewer"
foreach ($round in 1..5) {
    $order = if ($round % 2) { 'base','current' } else { 'current','base' }
    foreach ($scene in 'marker','reference') {
        foreach ($version in $order) {
            "$round $scene $version"
            $tree = "$root/$version-$scene"
            $binary = "$tree/desktop-$scene.omesh"
            if ((Get-FileHash $binary).Hash -ne (Get-FileHash "$root/base-$scene/desktop-$scene.omesh").Hash) {
                throw "Unexpected initial asset in $tree"
            }
            $log = "$tree/$round.log"
            $info = [Diagnostics.ProcessStartInfo]::new("$tree/olivia_editor.exe")
            $info.ArgumentList.Add($tree)
            $info.UseShellExecute = $false
            $info.CreateNoWindow = $true
            $info.RedirectStandardError = $info.RedirectStandardOutput = $true
            $process = [Diagnostics.Process]::Start($info)
            $trace = $process.StandardOutput.ReadToEndAsync()
            try {
                $opened = Wait-ViewerLog 'Opened Edit'
                if ($opened -notmatch 'm00=0\.974278\d m02=-?0\.0000000') { throw $opened }
                Wait-ViewerLog 'Measured Edit' | Out-Null
                $process.Refresh()
                $peak = $process.PeakWorkingSet64
                $window = $process.MainWindowHandle
                Send-ViewerEvent 256 116
                Send-ViewerEvent 257 116
                Wait-ViewerLog 'Input Play' | Out-Null
                Send-ViewerEvent 256 39
                Start-Sleep -Milliseconds 150
                Send-ViewerEvent 257 39
                Start-Sleep -Milliseconds 50
                Send-ViewerEvent 514 0
                $orbit = Wait-ViewerLog 'Input Play'
                if ($orbit -notmatch '(m00=\S+ m02=-0\.[1-9]\d+)') { throw $orbit }
                $pose = $Matches[1]
                $changes = @()
                if ($version -eq 'current') {
                    if ($scene -eq 'marker') { $changes += Measure-Export short }
                    else {
                        $changes += Measure-Export rough
                        $changes += Measure-Export green
                    }
                }
                Send-ViewerEvent 16 0
                if (!$process.WaitForExit(10000) -or $process.ExitCode) { throw "Editor failed in $tree" }
                $trace.Result | Set-Content "$tree/$round.txt"
                $process.StandardError.ReadToEnd() | Add-Content $log
                if (Select-String 'Skipped presentation' $log) { throw "Skipped frame in $log" }
            } finally {
                if (!$process.HasExited) { $process.CloseMainWindow() | Out-Null }
                $process.Dispose()
            }
            $result = [ordered]@{ round=$round; scene=$scene; version=$version; peak_bytes=$peak }
            $stdout = $trace.Result
            if ($stdout -notmatch 'first_present_ms=([\d.]+) samples=300') { throw 'Missing startup' }
            $result.startup_ms = $Matches[1]
            foreach ($metric in 'frame','host_outside_waits','fence_acquire_present') {
                if ($stdout -notmatch "${metric}_ms median=([\d.]+) p99=([\d.]+)") { throw "Missing $metric" }
                $result["${metric}_ms"] = $Matches[1]
                $result["${metric}_p99_ms"] = $Matches[2]
            }
            [pscustomobject]$result | Export-Csv "$root/frames.csv" -UseQuotes AsNeeded -Append
            if (!$changes) { continue }
            $commands = [regex]::Matches($stdout, '(?m)^\[\d+/\d+\].*')
            if ($commands.Count -ne $changes.Count) { throw 'Unexpected build command count' }
            foreach ($command in $commands) {
                if (!$command.Value.Contains("Generating desktop-$scene.omesh")) { throw $command.Value }
            }
            $previous = 0
            foreach ($stamp in [regex]::Matches($stdout, '(?m)^present_s=([\d.]+)')) {
                $now = [double]$stamp.Groups[1].Value
                foreach ($change in $changes) {
                    if ($now -ge $change.published_s -and $now -le $change.end_s) {
                        $change.longest_ms = [math]::Max([double]$change.longest_ms, ($now - $previous)*1000)
                    }
                }
                $previous = $now
            }
            foreach ($change in $changes) {
                if (!$change.longest_ms -or $previous -lt $change.end_s) { throw 'Incomplete trace' }
                $change.longest_ms = [math]::Round($change.longest_ms,4)
                $change | Select-Object * -ExcludeProperty published_s,end_s |
                    Export-Csv "$root/edits.csv" -UseQuotes AsNeeded -Append
            }
            [IO.File]::WriteAllBytes("$viewer/$scene.glb", [IO.File]::ReadAllBytes("$PWD/examples/mesh_viewer/$scene.glb"))
            cmake --build $tree --target olivia_assets | Out-Null
        }
    }
}
