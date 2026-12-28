# Developer PowerShell 7 from the repository root. Edit only scratch copies.
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
if ($env:VK_INSTANCE_LAYERS) { throw 'Disable diagnostic layers before timing' }
$root = New-Item -ItemType Directory "build/pbr-$([guid]::NewGuid())"
"Results in $root"
git archive -o "$root/base.zip" 1d8bf67
Expand-Archive "$root/base.zip" "$root/before"
foreach ($name in 'after','single','chain') {
    New-Item -ItemType Directory "$root/$name" | Out-Null
    Copy-Item benchmarks,cmake,examples,include,src,tools "$root/$name" -Recurse
}

# Generate only level zero in the comparison compiler. Keep the loader,
# shader and texture sampler identical across the two textured builds.
$path = "$root/single/tools/png.mjs"
$png = [IO.File]::ReadAllText($path)
$png = $png.Replace('= mipLayout(width, height);', '= mipLayout(width, height, true);')
$png = $png.Replace('    mipmaps(pixels, width, height, srgb);', '')
[IO.File]::WriteAllText($path, $png)
$variants = 'before','after','single','chain'
foreach ($name in $variants) {
    $tree = "$root/run-$name"
    $scene = if ($name -in 'single','chain') { 'ON' } else { 'OFF' }
    cmake -S "$root/$name/examples/mesh_viewer" -B $tree -G Ninja -DCMAKE_C_COMPILER=clang `
        -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_TESTING=OFF -DOLIVIA_BENCHMARK=ON "-DVIEWER_PBR=$scene" | Out-Null
    cmake --build $tree --parallel 8 --target olivia | Set-Content "$tree/build.log"
    cmake --build $tree --parallel 8 --target olivia
}

$glb = [IO.File]::ReadAllBytes("$PWD/examples/mesh_viewer/reference.glb")
$changed = $glb.Clone()
$field = '"roughnessFactor":0.25'
$start = [Text.Encoding]::ASCII.GetString($glb).IndexOf($field, [StringComparison]::Ordinal)
if ($start -lt 0) { throw 'Unexpected reference export' }
$changed[$start + $field.Length - 2] = [byte][char]'3'
foreach ($i in 1..5) {
    $order = if ($i % 2) { 'single','chain' } else { 'chain','single' }
    foreach ($name in $order) {
        $inputPath = "$root/$name/examples/mesh_viewer/reference.glb"
        $tree = "$root/run-$name"
        if ($i % 2) { [IO.File]::WriteAllBytes($inputPath, $changed) }
        else { [IO.File]::WriteAllBytes($inputPath, $glb) }
        $timer = [Diagnostics.Stopwatch]::StartNew()
        $log = cmake --build $tree --parallel 8 --target olivia
        $timer.Stop()
        if ($log[0] -notmatch '^\[1/1\] Generating desktop-reference.omesh') { throw "$log" }
        "$i $name prepare_ms=$([math]::Round($timer.Elapsed.TotalMilliseconds,2))" |
            Tee-Object -Append "$root/builds.txt"
    }
}
foreach ($name in 'single','chain') {
    [IO.File]::WriteAllBytes("$root/$name/examples/mesh_viewer/reference.glb", $glb)
    cmake --build "$root/run-$name" --target olivia | Out-Null
}
if ((Get-Item "$root/run-single/desktop-reference.omesh").Length -ne 801808 -or
    (Get-Item "$root/run-chain/desktop-reference.omesh").Length -ne 976584) {
    throw 'Unexpected texture layout'
}
foreach ($i in 1..5) {
    $order = $variants.Clone()
    if ($i % 2 -eq 0) { [array]::Reverse($order) }
    foreach ($name in $order) {
        $info = [Diagnostics.ProcessStartInfo]::new("$root/run-$name/olivia.exe")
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
