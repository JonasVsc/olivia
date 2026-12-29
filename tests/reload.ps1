# Developer PowerShell 7 on Windows, with Vulkan, Ninja, Clang and Node.js.
param([switch]$WithUI)
# Exercise the editor in a scratch project. Faults affect only the copies.
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$work = New-Item -ItemType Directory "build/reload-$([guid]::NewGuid())"
$game = "$work/Ação - sample game"
$tree = "$work/editor build 建"
"Scratch project in $work"
Copy-Item cmake,include,src,tools $work -Recurse
Copy-Item examples/mesh_viewer $game -Recurse
$glb = "$game/reference.glb"
$binary = "$tree/desktop-reference.omesh"
$original = [IO.File]::ReadAllBytes($glb)
# Change one factor in place without moving the binary chunk.
$json = [Text.Encoding]::UTF8.GetString($original, 20, [BitConverter]::ToInt32($original, 12))
$offset = $json.IndexOf('"roughnessFactor":0.25')
if ($offset -lt 0) { throw 'Missing polished material' }
$changed = $original.Clone()
$changed[20 + $offset + '"roughnessFactor":0.'.Length] = [byte][char]'7'
node tools/mesh.mjs desktop "$game/marker.glb" "$work/wrong.omesh"

# Inject a save or a wrong binary just after publication, before the worker
# returns from cmake --build. Keep the original asset target and command.
Add-Content "$work/tools/mesh.mjs" @'
import { existsSync } from "node:fs";
for (const [flag, destination] of [["next.glb", input], ["next.omesh", output]]) {
    const path = new URL("../" + flag, import.meta.url);
    if (existsSync(path)) {
        writeFileSync(destination, readFileSync(path));
        unlinkSync(path);
    }
}
'@
# Fail the first replacement after submitting and completing the texture copy.
$renderer = "$work/src/graphics/vulkan.c"
$source = [IO.File]::ReadAllText($renderer)
$pool = 'CREATE(asset->descriptors, vkCreateDescriptorPool, gpu.device, &pool);'
if (!$source.Contains($pool)) { throw 'Missing upload probe' }
[IO.File]::WriteAllText($renderer, $source.Replace($pool, @'
static unsigned attempts;
    if (++attempts == 2) {
        return success(VK_ERROR_OUT_OF_DEVICE_MEMORY, "injected descriptor pool allocation");
    }
    CREATE(asset->descriptors, vkCreateDescriptorPool, gpu.device, &pool);
'@))
$controls = if ($WithUI) { 'ON' } else { 'OFF' }
cmake -S $game -B $tree -G Ninja "-DOLIVIA_ROOT=$work" "-DVIEWER_UI=$controls" -DCMAKE_C_COMPILER=clang @(
    '-DCMAKE_BUILD_TYPE=RelWithDebInfo', '-DOLIVIA_BUILD_EDITOR=ON', '-DVIEWER_PBR=ON', '-DBUILD_TESTING=OFF'
)
cmake --build $tree --target olivia_editor olivia_module
$initial = (Get-FileHash $binary).Hash
$module = Get-Item "$tree/olivia_module.dll"
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class ReloadWindow {
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr window, int message, int key, int data);
}
'@
function Send-EditorEvent($message, $key) {
    if (!$window -or ![ReloadWindow]::PostMessage($window, $message, $key, 0)) { throw 'No editor window' }
}
function Wait-EditorEvent($prefix) {
    $read = $process.StandardError.ReadLineAsync()
    if (!$read.Wait(15000) -or $null -eq $read.Result) { throw "No $prefix from editor" }
    $line = $read.Result
    Write-Host $line
    if (!$line.Contains($prefix)) { throw "Expected $prefix, got $line" }
    if ($pose -and $line.Contains(' Play ') -and !$line.Contains($pose)) { throw 'Camera reset' }
    return $line
}

$editor = Get-Content "$tree/editor-RelWithDebInfo.txt" -Encoding utf8
$info = [Diagnostics.ProcessStartInfo]::new($editor)
$info.ArgumentList.Add($tree)
$info.UseShellExecute = $false
$info.CreateNoWindow = $true
$info.RedirectStandardError = $info.RedirectStandardOutput = $true
$process = [Diagnostics.Process]::Start($info)
$log = $process.StandardOutput.ReadToEndAsync()
$pose = $null
try {
    Wait-EditorEvent 'Opened Edit' | Out-Null
    $process.Refresh()
    $window = $process.MainWindowHandle
    Send-EditorEvent 256 116
    Send-EditorEvent 257 116
    Wait-EditorEvent 'Input Play' | Out-Null
    Send-EditorEvent 256 39
    Start-Sleep -Milliseconds 150
    Send-EditorEvent 257 39
    Start-Sleep -Milliseconds 60
    Send-EditorEvent 514 0
    if ((Wait-EditorEvent 'Input Play') -notmatch '(m00=\S+ m02=-0\.[1-9]\d+)') { throw 'No orbit' }
    $pose = $Matches[1]

    [IO.File]::WriteAllBytes($glb, $original[0..42])
    Wait-EditorEvent 'Asset build failed' | Out-Null
    if ((Get-FileHash $binary).Hash -ne $initial) { throw 'Bad export replaced the binary' }
    Copy-Item "$work/wrong.omesh" "$work/next.omesh"
    [IO.File]::WriteAllBytes($glb, $changed)
    Wait-EditorEvent 'Unexpected asset layout' | Out-Null
    [IO.File]::WriteAllBytes($glb, $changed)
    Wait-EditorEvent 'injected descriptor pool allocation' | Out-Null
    Wait-EditorEvent 'Upload failed' | Out-Null
    Send-EditorEvent 514 0
    Wait-EditorEvent 'Input Play' | Out-Null
    $updated = (Get-FileHash $binary).Hash
    if ($updated -eq $initial) { throw 'Expected a new binary' }

    # The same export must retry the failed upload, then skip a redundant one.
    [IO.File]::WriteAllBytes($glb, $changed)
    Wait-EditorEvent 'Asset Play' | Out-Null
    [IO.File]::WriteAllBytes($glb, $changed)
    Wait-EditorEvent 'Unchanged asset' | Out-Null

    # A second export arrives while the first build is still in progress.
    # Only the last result (already active) may reach the window.
    [IO.File]::WriteAllBytes("$work/next.glb", $changed)
    [IO.File]::WriteAllBytes($glb, $original)
    Wait-EditorEvent 'Unchanged asset' | Out-Null
    if ((Get-FileHash $binary).Hash -ne $updated) { throw 'Lost second save' }
    [IO.File]::WriteAllBytes($glb, $original)
    Wait-EditorEvent 'Asset Play' | Out-Null
    if ((Get-FileHash $binary).Hash -ne $initial) { throw 'Restore failed' }
    if ((Get-Item $module.FullName).LastWriteTimeUtc -ne $module.LastWriteTimeUtc) {
        throw 'Asset update rebuilt the game'
    }
    if ($WithUI) {
        $hud = "$game/hud.c"
        $code = [IO.File]::ReadAllText($hud)
        [IO.File]::WriteAllText($hud, $code + "`n#error invalid screen")
        Wait-EditorEvent 'Build failed' | Out-Null
        [IO.File]::WriteAllText($hud, $code.Replace('.id = HUD_RESET', '.id = HUD_ANGLE'))
        Wait-EditorEvent 'Rejected game UI' | Out-Null
        Wait-EditorEvent 'Module publication failed' | Out-Null
        Send-EditorEvent 514 0
        Wait-EditorEvent 'Input Play' | Out-Null

        # Move Reset to the top and show the second existing value slot.
        $angle = $code.IndexOf('    {.id = HUD_ANGLE')
        $button = $code.IndexOf('    {.id = HUD_RESET')
        $end = $code.IndexOf('};', $button)
        $number = $code.Substring($angle, $button - $angle)
        $elevation = $number.Replace('HUD_ANGLE', '4').Replace('Azimuth', 'Elevation').Replace(
            'VIEW_AZIMUTH', 'VIEW_ELEVATION')
        $changedHUD = $code.Substring(0, $angle) +
            $code.Substring($button, $end - $button).Replace('Reset view', 'Center') +
            $number + $elevation + $code.Substring($end)
        $timer = [Diagnostics.Stopwatch]::StartNew()
        [IO.File]::WriteAllText($hud, $changedHUD)
        Wait-EditorEvent 'Reloaded Play' | Out-Null
        Write-Host "HUD reload ms: $($timer.Elapsed.TotalMilliseconds)"
        $pose = $null
        $point = (36 -shl 16) + 80
        [ReloadWindow]::PostMessage($window, 513, 1, $point) | Out-Null
        [ReloadWindow]::PostMessage($window, 514, 0, $point) | Out-Null
        if ((Wait-EditorEvent 'Input Play') -notmatch 'm02=-?0\.0000000') {
            throw 'Click on moved button failed to reset the camera'
        }
        Write-Host 'Passed UI rejection, replacement and reset'
    }
    Send-EditorEvent 16 0
    if (!$process.WaitForExit(10000) -or $process.ExitCode) { throw 'Editor failed' }
    $log.Result | Set-Content "$work/commands.log"
    if ($log.Result -match '_spv\.h|VUID|SYNC-HAZARD|Validation Error' -or
        (!$WithUI -and $log.Result -match 'Building C|Linking')) {
        throw "Unexpected rebuild or validation error in $work/commands.log"
    }
    'Passed asset rollback, retry and supersession in Play'
} finally {
    if (!$process.HasExited) { $process.CloseMainWindow() | Out-Null }
    $process.Dispose()
}
