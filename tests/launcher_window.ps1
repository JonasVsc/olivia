# PowerShell 7 on Windows. Exercise a built launcher without changing the user's settings.
param([Parameter(Mandatory)][string]$Binary)
$ErrorActionPreference = 'Stop'
$work = (New-Item -ItemType Directory "build/launcher-$([guid]::NewGuid().ToString('N').Substring(0, 8))").FullName
$games = (New-Item -ItemType Directory "$work/Jogos para a integração do launcher").FullName
$settings = New-Item -ItemType Directory "$work/Olivia/Launcher"
[IO.File]::WriteAllText("$settings/root", $games)

Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class LauncherWindow {
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern IntPtr FindWindowExW(IntPtr parent, IntPtr after, string type, string title);
    [DllImport("user32.dll")] private static extern int GetWindowThreadProcessId(IntPtr window, out int pid);
    [DllImport("user32.dll")] public static extern IntPtr GetWindow(IntPtr window, int command);
    [DllImport("user32.dll")] public static extern IntPtr SendMessageTimeoutW(
        IntPtr window, uint message, IntPtr key, IntPtr data, uint flags, uint timeout, out IntPtr result);
    public static IntPtr Find(int pid) {
        IntPtr window = IntPtr.Zero;
        while ((window = FindWindowExW(IntPtr.Zero, window, "OliviaLauncher", null)) != IntPtr.Zero) {
            GetWindowThreadProcessId(window, out int owner);
            if (owner == pid) return window;
        }
        return IntPtr.Zero;
    }
}
'@
function Send-LauncherMessage([int]$Message, [int]$Key = 0) {
    # Send directly so TranslateMessage cannot insert a character between UTF-16 units.
    $result = [IntPtr]::Zero
    if ([LauncherWindow]::SendMessageTimeoutW($window, $Message, $Key, 0, 2, 10000, [ref]$result) -eq 0) {
        throw "Cannot deliver message $Message to the launcher"
    }
}
function Send-LauncherKey([int]$Key) {
    Send-LauncherMessage 0x100 $Key
    Send-LauncherMessage 0x101 $Key
}

$start = [Diagnostics.ProcessStartInfo]::new((Resolve-Path -LiteralPath $Binary).Path)
$start.UseShellExecute = $false
$start.WindowStyle = 'Hidden'
$start.Environment['LOCALAPPDATA'] = $work
$window = [IntPtr]::Zero
$process = [Diagnostics.Process]::Start($start)
try {
    if (!$process.WaitForInputIdle(10000)) { throw 'Launcher did not reach its event loop' }
    $window = [LauncherWindow]::Find($process.Id)
    if ($window -eq 0) { throw 'Launcher window missing' }
    if ([LauncherWindow]::GetWindow($window, 5) -ne 0) { throw 'Found a native child control' }

    # Tab from the empty list to New project. WM_CHAR delivers UTF-16 code units.
    Send-LauncherKey 9
    foreach ($unit in 'Ação🙂x'.ToCharArray()) { Send-LauncherMessage 0x102 ([int]$unit) }
    Send-LauncherKey 8
    Send-LauncherKey 13
} finally {
    if ($window -ne 0 -and !$process.HasExited) { Send-LauncherMessage 0x10 }
    if (!$process.WaitForExit(10000)) { throw 'Launcher failed to close' }
}
if ($process.ExitCode -or (Get-ChildItem -LiteralPath $games -Directory).Count -ne 1 -or
    [IO.File]::ReadAllText("$games/Ação🙂/olivia.project") -cne "1`n") {
    throw "Expected one Unicode project in $games"
}
foreach ($file in 'CMakeLists.txt','game.cmake','game.c','game.h','test_game.c','wasm.mjs') {
    if ((Get-FileHash -LiteralPath "$games/Ação🙂/$file").Hash -ne
        (Get-FileHash -LiteralPath "examples/minimal_game/$file").Hash) {
        throw "Unexpected copy of $file"
    }
}
"Passed launcher window, Unicode editing and creation in $games"
