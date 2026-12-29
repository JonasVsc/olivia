# Developer PowerShell 7 on Windows. Run from the Olivia root.
param([string] $Blender = 'C:/Program Files/Blender Foundation/Blender 5.3/blender.exe')
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
if ($env:VK_INSTANCE_LAYERS) { throw 'Disable diagnostic layers before timing' }
$work = New-Item -ItemType Directory "build/011/measure-$([guid]::NewGuid())"
"Results in $work"
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class OliviaSaveWindow {
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr window, int message, int key, int data);
}
'@
function Send-ViewerEvent($message, $key) {
    $editor.Refresh()
    if (!$editor.MainWindowHandle -or ![OliviaSaveWindow]::PostMessage($editor.MainWindowHandle, $message, $key, 0)) {
        throw 'No editor window'
    }
}

function Wait-ViewerPose($prefix) {
    $deadline = [datetime]::UtcNow.AddSeconds(15)
    do {
        Start-Sleep -Milliseconds 50
        $line = Get-Content "$tree/editor.log" -Tail 1
        if ($line -match "^$prefix (m00=\S+ m02=\S+)") { return $Matches[1] }
    } while (!$editor.HasExited -and [datetime]::UtcNow -lt $deadline)
    throw "Expected $prefix in $tree/editor.log, got $line"
}

foreach ($name in 'marker', 'reference') {
    $viewer = "$work/$name project"
    $tree = "$work/$name"
    Copy-Item examples/mesh_viewer $viewer -Recurse
    $pbr = if ($name -eq 'reference') { 'ON' } else { 'OFF' }
    cmake -S $viewer -B $tree -G Ninja "-DOLIVIA_ROOT=$PWD" -DCMAKE_C_COMPILER=clang @(
        '-DCMAKE_BUILD_TYPE=Release', '-DOLIVIA_BUILD_EDITOR=ON', "-DVIEWER_PBR=$pbr", '-DBUILD_TESTING=OFF'
    ) | Out-Null
    cmake --build $tree --parallel 8 --verbose | Set-Content "$tree/build.log"
    cmake --build $tree --parallel 8
    $info = [Diagnostics.ProcessStartInfo]::new("$tree/olivia_editor.exe")
    $info.ArgumentList.Add($tree)
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $info.RedirectStandardOutput = $info.RedirectStandardError = $true
    $editor = [Diagnostics.Process]::Start($info)
    $builds = $editor.StandardOutput.ReadToEndAsync()
    # Leave each presentation timestamp visible to Blender before the next edit.
    $stream = [IO.FileStream]::new("$tree/editor.log", 'Create', 'Write', 'ReadWrite', 1)
    $copy = $editor.StandardError.BaseStream.CopyToAsync($stream)
    try {
        $pose = Wait-ViewerPose 'Opened Edit'
        if ($pbr -eq 'ON') {
            Send-ViewerEvent 256 116
            Send-ViewerEvent 257 116
            Wait-ViewerPose 'Input Play' | Out-Null
            Send-ViewerEvent 256 39
            Start-Sleep -Milliseconds 150
            Send-ViewerEvent 257 39
            Start-Sleep -Milliseconds 60
            Send-ViewerEvent 514 0
            $pose = Wait-ViewerPose 'Input Play'
            if ($pose -notmatch 'm02=-0\.[1-9]') { throw 'Camera did not orbit' }
        }
        $info = [Diagnostics.ProcessStartInfo]::new($Blender)
        $info.UseShellExecute = $false
        $profileDir = New-Item -ItemType Directory "$tree/profile"
        foreach ($key in @($info.Environment.Keys)) {
            if ($key -like 'BLENDER_USER_*') { $info.Environment.Remove($key) | Out-Null }
        }
        foreach ($key in 'BLENDER_USER_RESOURCES','TEMP','TMP','TMPDIR') {
            $info.Environment[$key] = $profileDir.FullName
        }
        foreach ($arg in '--factory-startup','--disable-autoexec','--no-window-focus','--gpu-backend','opengl',
                 '--enable-event-simulate',"$viewer/$name.blend",'--python-exit-code','1','--python',
                 "$PSScriptRoot/save.py",'--',$tree,$pose) { $info.ArgumentList.Add($arg) }
        $info.RedirectStandardOutput = $info.RedirectStandardError = $true
        $process = [Diagnostics.Process]::Start($info)
        $log = $process.StandardOutput.ReadToEndAsync()
        $errors = $process.StandardError.ReadToEndAsync()
        try {
            if (!$process.WaitForExit(150000)) {
                $process.Kill($true)
                throw 'Blender timeout'
            }
            $log.Result + $errors.Result | Set-Content "$tree/blender.log"
            if ($process.ExitCode -or $log.Result -notmatch 'OLIVIA_SAVE_TIMING passed' -or
                $errors.Result -match 'Traceback') { throw "Check $tree/blender.log" }
        } finally {
            $process.Dispose()
        }
        Send-ViewerEvent 16 0
        if (!$editor.WaitForExit(10000) -or $editor.ExitCode) { throw 'Editor failed' }
        $builds.Result | Set-Content "$tree/builds.log"
        if ($builds.Result -match 'Building C|Linking|_spv\.h') { throw 'Unexpected rebuild' }
        Get-Content "$tree/save.csv"
    } finally {
        if (!$editor.HasExited) { $editor.CloseMainWindow() | Out-Null }
        $copy.Wait(5000) | Out-Null
        $stream.Dispose()
        $editor.Dispose()
    }
}
