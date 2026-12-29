# Developer PowerShell 7, a trusted desktop build and a scratch viewer copy.
# -Copper replaces reference.glb. -SaveChecks saves the scratch reference.blend and GLB.
# -Checks corrupts and repairs the build artifact.
param(
    [Parameter(Mandatory)][string] $Build,
    [Parameter(Mandatory)][string] $Output,
    [string] $Config = 'Release',
    [switch] $Copper,
    [switch] $Checks,
    [switch] $SaveChecks,
    [string] $Blender = 'C:/Program Files/Blender Foundation/Blender 5.3/blender.exe'
)
$ErrorActionPreference = 'Stop'
$tree = (Get-Item -LiteralPath $Build).FullName
$settings = @(Get-ChildItem -LiteralPath $tree -File -Filter '*.mesh-settings')
if ($settings.Count -ne 1) { throw 'Select a fresh viewer build with one mesh' }
$mode, $glb = Get-Content -LiteralPath $settings[0].FullName
if ($mode -notin 'desktop', 'desktop-pbr') { throw 'Select a desktop build' }
$blend = (Get-Item -LiteralPath ([IO.Path]::ChangeExtension($glb, '.blend'))).FullName
$path = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)

# Isolate preferences and the recovery file Blender writes on exit.
$work = (New-Item -ItemType Directory "$tree/blender-$([guid]::NewGuid())").FullName
$info = [Diagnostics.ProcessStartInfo]::new($Blender)
$info.UseShellExecute = $false
$info.RedirectStandardOutput = $info.RedirectStandardError = $true
foreach ($key in @($info.Environment.Keys)) {
    if ($key -like 'BLENDER_USER_*') { $info.Environment.Remove($key) | Out-Null }
}
foreach ($key in 'BLENDER_USER_RESOURCES', 'TEMP', 'TMP', 'TMPDIR') {
    $info.Environment[$key] = $work
}
foreach ($argument in '--factory-startup', '--disable-autoexec', '--no-window-focus',
         '--window-maximized', $blend, '--python-exit-code', '1', '--python',
         "$PSScriptRoot/preview.py", '--', $tree, $path, $Config) {
    $info.ArgumentList.Add($argument)
}
if ($Copper) { $info.ArgumentList.Add('--copper') }
if ($Checks) { $info.ArgumentList.Add('--checks') }
if ($SaveChecks) { $info.ArgumentList.Add('--save-checks') }

$process = [Diagnostics.Process]::Start($info)
try {
    $log = $process.StandardOutput.ReadToEndAsync()
    $errors = $process.StandardError.ReadToEndAsync()
    $clock = [Diagnostics.Stopwatch]::StartNew()
    $peak = 0L
    while (!$process.WaitForExit(50)) {
        if ($clock.Elapsed.TotalSeconds -gt 120) {
            $process.Kill($true)
            throw 'Timed out waiting for Blender viewport capture'
        }
        $process.Refresh()
        try {
            $peak = [Math]::Max($peak, $process.PeakWorkingSet64)
        } catch {
            if (!$process.HasExited) { throw }
        }
    }
    $log.Result
    $errors.Result
    "OLIVIA_BLENDER peak_bytes=$peak"
    if ($process.ExitCode -or $log.Result -notmatch '(?m)^OLIVIA_CAPTURE passed\r?$' -or
        ($SaveChecks -and $log.Result -notmatch '(?m)^OLIVIA_PENDING_SAVE passed\r?$') -or
        ($log.Result + $errors.Result) -match 'Traceback \(most recent call last\)') {
        throw "No successful viewport capture (exit $($process.ExitCode))"
    }
} finally {
    $process.Dispose()
}
