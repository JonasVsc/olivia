# Developer PowerShell 7 on Windows, with Vulkan, Ninja, Clang and Node.js.
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$work = (New-Item -ItemType Directory "build/content-$([guid]::NewGuid())").FullName
$game = "$work/Ação - viewer"
$tree = "$work/editor build"
$blender = Join-Path $work 'Test Blender.exe'
"Scratch project in $work"
Copy-Item cmake,include,src,tools $work -Recurse
Copy-Item examples/mesh_viewer $game -Recurse
cmake -S $game -B $tree -G Ninja "-DOLIVIA_ROOT=$work" "-DOLIVIA_BLENDER=$work/missing.exe" @(
    '-DCMAKE_C_COMPILER=clang',
    '-DCMAKE_BUILD_TYPE=Release', '-DOLIVIA_BUILD_EDITOR=ON', '-DVIEWER_SCENE=ON', '-DBUILD_TESTING=OFF'
)
cmake --build $tree --target olivia_editor olivia_module

# Publish complete argument lists. Stay alive so waiting for Blender would stall the next input.
@'
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <direct.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>

int wmain(int argc, wchar_t **argv) {
    const wchar_t *directory = _wgetenv(L"OLIVIA_PROBE_DIR");
    if (!directory || _wchdir(directory)) {
        return 1;
    }
    char path[48], temp[48];
    snprintf(path, sizeof path, "args-%lu.txt", GetCurrentProcessId());
    snprintf(temp, sizeof temp, "args-%lu.tmp", GetCurrentProcessId());
    FILE *file = fopen(temp, "w,ccs=UTF-8");
    if (!file) {
        return 1;
    }
    for (int i = 1; i < argc; ++i) {
        fwprintf(file, L"%ls\n", argv[i]);
    }
    if (fclose(file) || rename(temp, path)) {
        return 1;
    }
    for (int i = 0; i < 600 && _access("release", 0); ++i) {
        Sleep(50);
    }
    return 0;
}
'@ | Set-Content "$work/probe.c"
clang -std=c23 -Wall -Wextra "$work/probe.c" -o $blender

Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class ContentWindow {
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    static extern IntPtr FindWindowExW(IntPtr parent, IntPtr after, string type, string title);
    [DllImport("user32.dll")] static extern int GetWindowThreadProcessId(IntPtr window, out int pid);
    [DllImport("user32.dll")] public static extern IntPtr SetThreadDpiAwarenessContext(IntPtr context);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr window, int message, int key, int data);
    public static IntPtr Find(int pid) {
        IntPtr window = IntPtr.Zero;
        while ((window = FindWindowExW(IntPtr.Zero, window, "Olivia", null)) != IntPtr.Zero) {
            GetWindowThreadProcessId(window, out int owner);
            if (owner == pid) return window;
        }
        return IntPtr.Zero;
    }
}
'@
function Send-EditorMessage($message, $key = 0, $data = 0) {
    if (!$window -or ![ContentWindow]::PostMessageW($window, $message, $key, $data)) {
        throw "Cannot send message $message to editor"
    }
}
function Wait-EditorLine($expected) {
    $read = $process.StandardError.ReadLineAsync()
    if (!$read.Wait(10000) -or !$read.Result) { throw "No $expected from editor" }
    if (!$read.Result.Contains($expected)) { throw "Expected $expected, got $($read.Result)" }
    Write-Host $read.Result
}
function Send-EditorKey($key) {
    Send-EditorMessage 256 $key
    Send-EditorMessage 257 $key
    # A release without a press gives a frame boundary without activating a row.
    Send-EditorMessage 514
    Wait-EditorLine 'Input Edit'
}
function Send-EditorClick($x, $y) {
    $point = ($y -shl 16) + $x
    Send-EditorMessage 513 1 $point
    Send-EditorMessage 514 0 $point
}
function Wait-BlenderLaunch($expected) {
    $timer = [Diagnostics.Stopwatch]::StartNew()
    do {
        $files = @(Get-ChildItem $work -Filter 'args-*.txt' | Where-Object Name -NotIn $seen)
        if ($timer.Elapsed.TotalSeconds -gt 5) { throw 'No Blender launch' }
        if (!$files.Count) { Start-Sleep -Milliseconds 20 }
    } until ($files.Count)
    if ($files.Count -ne 1) { throw "Expected one launch, got $($files.Count)" }
    $actual = (Get-Content $files[0].FullName) -join "`n"
    if ($actual.Replace('\', '/') -cne ($expected -join "`n").Replace('\', '/')) {
        throw "Expected $expected, got $actual"
    }
    $seen.Add($files[0].Name)
}

$seen = [Collections.Generic.List[string]]::new()
$info = [Diagnostics.ProcessStartInfo]::new("$tree/olivia_editor.exe")
$info.ArgumentList.Add($tree)
$info.Environment['OLIVIA_BLENDER'] = $blender
$info.Environment['OLIVIA_PROBE_DIR'] = $work
$info.UseShellExecute = $false
$info.CreateNoWindow = $true
$info.WindowStyle = 'Hidden'
$info.RedirectStandardError = $true
$window = [IntPtr]::Zero
$process = [Diagnostics.Process]::Start($info)
# Match the editor's physical pixels even at non-default display scaling.
$dpi = [ContentWindow]::SetThreadDpiAwarenessContext(-4)
try {
    Wait-EditorLine 'Opened Edit'
    $window = [ContentWindow]::Find($process.Id)
    Send-EditorClick 150 408 # First row in the bottom Content Browser
    Wait-EditorLine 'Input Edit'
    Wait-BlenderLaunch @('--disable-autoexec', '--python-exit-code', '1', "$game/marker.blend",
                         '--python', "$work/tools/blender.py")
    Send-EditorKey 9  # Tab to marker.oscene
    Send-EditorKey 13 # Enter
    Wait-BlenderLaunch @('--factory-startup', '--disable-autoexec', '--python-exit-code', '1',
                         '--python', "$work/tools/blender_scene.py", '--', "$game/marker.glb",
                         "$game/marker.oscene", 'marker')
    Send-EditorClick 930 165 # Increase X without saving
    Wait-EditorLine 'Input Edit'
    Send-EditorKey 113 # Hide Inspector with edits pending
    Send-EditorKey 114 # Hide and reopen the browser
    Send-EditorKey 114
    Send-EditorClick 150 432
    Wait-EditorLine 'marker.oscene: Save inspector changes first'
    Wait-EditorLine 'Input Edit'
    Send-EditorMessage 16
    if (!$process.WaitForExit(10000) -or $process.ExitCode) { throw 'Editor failed to close' }
    $launches = @(Get-ChildItem $work -Filter 'args-*.txt')
    if ($launches.Count -ne 2) { throw 'Extra Blender launch' }
    foreach ($launch in $launches) {
        $child = Get-Process -Id ([int]$launch.BaseName.Substring(5))
        if ($child.Path -ne $blender) { throw 'Lost a Blender instance' }
    }
    'Passed Content Browser mesh, scene and unsaved edit checks'
} finally {
    [void][ContentWindow]::SetThreadDpiAwarenessContext($dpi)
    Set-Content "$work/release" ''
    if (!$process.HasExited) {
        if (!$window) { $window = [ContentWindow]::Find($process.Id) }
        if ($window) { Send-EditorMessage 16 }
        if (!$process.WaitForExit(5000)) { $process.Kill() }
    }
    $process.Dispose()
}
