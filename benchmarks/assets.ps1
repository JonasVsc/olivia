# Run from Olivia in Developer PowerShell. Keep edits in disposable trees.
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
if ($env:VK_INSTANCE_LAYERS) { throw 'Disable diagnostic layers before timing' }
$root = New-Item -ItemType Directory "build/assets-$([guid]::NewGuid())"
"Results in $root"
git archive -o "$root/base.zip" 8528267
Expand-Archive "$root/base.zip" "$root/base"
New-Item -ItemType Directory "$root/binary" | Out-Null
Copy-Item benchmarks,cmake,examples,include,src,tools "$root/binary" -Recurse
$marker = [IO.File]::ReadAllBytes("$PWD/examples/mesh_viewer/marker.glb")
$edit = $marker.Clone()
$offset = 28 + [BitConverter]::ToUInt32($marker, 12)
foreach ($i in 19,20,30,31) {
    $x = $offset + 12 * $i
    if ([BitConverter]::ToSingle($marker, $x) -ne [float]0.18) { throw 'Unexpected marker' }
    [BitConverter]::GetBytes([float]0.10).CopyTo($edit, $x)
}

foreach ($i in 1..5) {
    $order = if ($i % 2) { 'base','binary' } else { 'binary','base' }
    foreach ($name in $order) {
        $game = "$root/$name/examples/mesh_viewer"
        $tree = "$root/$name$i"
        [IO.File]::WriteAllBytes("$game/marker.glb", $marker)
        if ($name -eq 'base') { [IO.File]::WriteAllText("$game/mesh.c", '') }
        cmake -S $game -B $tree -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_TESTING=OFF -DOLIVIA_BENCHMARK=ON | Out-Null
        foreach ($case in 'clean','unchanged','asset','private','header') {
            switch ($case) {
                'asset'   { [IO.File]::WriteAllBytes("$game/marker.glb", $edit) }
                'private' { (Get-Item "$game/game.c").LastWriteTime = Get-Date }
                'header'  { (Get-Item "$root/$name/include/olivia.h").LastWriteTime = Get-Date }
            }
            $timer = [Diagnostics.Stopwatch]::StartNew()
            if ($name -eq 'base' -and $case -in 'clean','asset') {
                node "$game/prepare.mjs" | Out-Null
            }
            $log = cmake --build $tree --parallel 8 --target olivia
            $timer.Stop()
            $log | Set-Content "$tree/$case.log"
            $objects = ($log | Select-String 'Building C object').Count
            $links = ($log | Select-String 'Linking C').Count
            "$i $name $case $([math]::Round($timer.Elapsed.TotalMilliseconds,2)) $objects $links" |
                Tee-Object -Append "$root/builds.txt"
            if ($i -eq 1 -and $case -eq 'clean') {
                $out = New-Item -ItemType Directory "$root/play-$name"
                Copy-Item "$tree/olivia.exe" $out
                if ($name -eq 'binary') { Copy-Item "$tree/desktop-marker.omesh" $out }
            }
        }
    }
}

$reuse = New-Item -ItemType Directory "$root/play-reuse"
Copy-Item "$root/play-binary/olivia.exe" $reuse
node benchmarks/mesh.mjs "$root/play-binary/desktop-marker.omesh" "$reuse/desktop-marker.omesh"
foreach ($i in 1..5) {
    $order = if ($i % 2) { 'base','binary','reuse' } else { 'reuse','binary','base' }
    foreach ($name in $order) {
        $info = [Diagnostics.ProcessStartInfo]::new("$root/play-$name/olivia.exe")
        $info.UseShellExecute = $false
        $info.CreateNoWindow = $true
        $info.RedirectStandardOutput = $true
        $process = [Diagnostics.Process]::Start($info)
        $peak = 0
        while (!$process.WaitForExit(10)) {
            $process.Refresh()
            try { $peak = [Math]::Max($peak, $process.PeakWorkingSet64) }
            catch { if (!$process.HasExited) { throw } }
        }
        $result = $process.StandardOutput.ReadToEnd().Trim()
        if ($process.ExitCode -or $result -notmatch 'samples=300') { throw "$name failed" }
        $process.Dispose()
        "$i $name peak_bytes=$peak`n$result" | Tee-Object -Append "$root/replays.txt"
    }
}
