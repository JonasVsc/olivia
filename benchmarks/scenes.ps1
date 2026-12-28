# Run from Olivia in Developer PowerShell 7 with Clang, Ninja and the Vulkan SDK.
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
if ($env:VK_INSTANCE_LAYERS) { throw 'Disable diagnostic layers before timing' }
$root = New-Item -ItemType Directory "build/scenes-$([guid]::NewGuid())"
"Results in $root"
git archive -o "$root/base.zip" 1b5f715
Expand-Archive "$root/base.zip" "$root/base"
Copy-Item examples/mesh_viewer "$root/viewer" -Recurse
$options = @('-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release', '-DBUILD_TESTING=OFF')
foreach ($kind in 'marker','reference') {
    $flags = $options + @('-DCMAKE_C_COMPILER=clang', '-DOLIVIA_BENCHMARK=ON',
                          "-DVIEWER_PBR=$($kind -eq 'reference')")
    cmake -S "$root/base/examples/mesh_viewer" -B "$root/base-$kind" @flags | Out-Null
    cmake -S "$root/viewer" -B "$root/scene-$kind" @flags "-DOLIVIA_ROOT=$PWD" -DVIEWER_SCENE=ON | Out-Null
    foreach ($version in 'base','scene') {
        $tree = "$root/$version-$kind"
        cmake --build $tree --parallel 8 --verbose | Set-Content "$tree/build.log"
        cmake --build $tree --parallel 8
    }
    foreach ($i in 1..5) {
        $order = if ($i % 2) { 'base','scene' } else { 'scene','base' }
        foreach ($version in $order) {
            $info = [Diagnostics.ProcessStartInfo]::new("$root/$version-$kind/olivia.exe")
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
            if ($process.ExitCode -or $result -notmatch 'samples=300') { throw "$version failed" }
            $process.Dispose()
            "$kind $i $version peak_bytes=$peak`n$result" | Tee-Object -Append "$root/replays.txt"
        }
    }
}

$scene = "$root/viewer/marker.oscene"
$initial = [IO.File]::ReadAllBytes($scene)
clang -std=c23 -O3 -DNDEBUG -Wall -Wextra -Isrc benchmarks/scene_io.c src/scene.c src/scene_file.c src/platform/asset.c -o "$root/io.exe"
& "$root/io.exe" $scene | Tee-Object "$root/io.txt"
if ((Get-FileHash $scene).Hash -ne (Get-FileHash examples/mesh_viewer/marker.oscene).Hash) {
    throw 'Initial placement not restored'
}

# Repeat the same edit against the standalone and embedded copies.
$edited = $initial.Clone()
[BitConverter]::GetBytes([float]0.50).CopyTo($edited, 124)
[BitConverter]::GetBytes([uint32]2).CopyTo($edited, 132)
[BitConverter]::GetBytes([float]0.10).CopyTo($edited, 152)
$desktop = "$root/scene-marker"
$web = "$root/web"
cmake -S "$root/viewer" -B $web @options "-DOLIVIA_ROOT=$PWD" -DVIEWER_SCENE=ON --toolchain "$PWD/cmake/wasm32.cmake" | Out-Null
cmake --build $web --parallel 8 | Out-Null
$exe = Get-Item "$desktop/olivia.exe"
foreach ($i in 1..6) {
    $next = if ($i % 2) { $edited } else { $initial }
    [IO.File]::WriteAllBytes($scene, $next)
    $order = if ($i % 2) { $desktop,$web } else { $web,$desktop }
    foreach ($tree in $order) {
        $timer = [Diagnostics.Stopwatch]::StartNew()
        $log = cmake --build $tree --parallel 8 --target olivia
        $timer.Stop()
        $log | Set-Content "$tree/edit-$i.log"
        $objects = ($log | Select-String 'Building C object').Count
        $links = ($log | Select-String 'Linking C').Count
        if ($objects -ne [int]($tree -eq $web) -or $links -ne $objects) { throw "Unexpected work in $tree" }
        "$i $(Split-Path $tree -Leaf) $($timer.Elapsed.TotalMilliseconds) ms" | Tee-Object -Append "$root/package.txt"
    }
    if ((Get-FileHash $scene).Hash -ne (Get-FileHash "$desktop/marker.oscene").Hash -or
        $exe.LastWriteTimeUtc -ne (Get-Item $exe.FullName).LastWriteTimeUtc) { throw 'Bad desktop update' }
    node "$root/viewer/wasm.mjs" "$web/olivia.wasm" "$web/web-marker.omesh" $scene
}
