# Usage: .\script\context.ps1 [path fragment] [-Limit 20]
param(
    [string]$Filter = '',
    [ValidateRange(1, 1000)]
    [int]$Limit = 20
)

$root = Split-Path -Parent $PSScriptRoot
$files = git -C $root ls-files -- engine games
if ($LASTEXITCODE -ne 0) { throw 'Could not list tracked project files.' }

$matchesByFolder = @($files |
    Where-Object { $_.IndexOf($Filter, [StringComparison]::OrdinalIgnoreCase) -ge 0 } |
    Group-Object { $_.Substring(0, $_.LastIndexOf('/')) })

if (!$matchesByFolder.Count) { return 'No matching tracked files in engine/ or games/.' }
foreach ($folder in ($matchesByFolder | Select-Object -First $Limit)) {
    $names = $folder.Group | Select-Object -First 8 | ForEach-Object { Split-Path -Leaf $_ }
    $more = if ($folder.Count -gt 8) { " (+$($folder.Count - 8) files)" }
    "$($folder.Name)/ $($names -join ' ')$more"
}
if ($matchesByFolder.Count -gt $Limit) {
    "+$($matchesByFolder.Count - $Limit) folders. Narrow the filter or increase -Limit."
}
