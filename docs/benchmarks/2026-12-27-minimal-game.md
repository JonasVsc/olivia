# Minimal game on Windows

Measured on 2026-12-27 using the Task 003 working tree based on `7cc2fbe`.

## Finding

Across five runs, the median clean Debug build took 649.4 ms. Touching
only the desktop entry point rebuilt one object and linked the executable
in a median 245.3 ms. In an optimized timed replay the median interval from
entry to the first successful return from `vkQueuePresentKHR` was 157.534 ms.

These are initial reference measurements. The preceding revision printed a
line and exited, so it cannot provide a comparable graphical workload.
The results describe this machine and driver. They do not establish a
speedup over an earlier game.

## Environment

- Windows x64 build 26300, Ryzen 5 9600X, Radeon RX 7600 and integrated
  AMD Radeon Graphics, Vulkan API 1.4.315 on both adapters. The renderer
  selects the first compatible device. The run did not log the selected
  adapter.
- CMake 4.5.1, Ninja 1.13.2, Clang 22.1.3 with LLD, Vulkan SDK 1.4.363.1
  and Slang 2026.17. Debug used `-O0 -g`. RelWithDebInfo used
  `-O2 -DNDEBUG -g`. Both compiled C with `-std=c23`.
- Run the commands below from the repository root in Visual Studio 2026
  Developer PowerShell with Clang, Ninja and Slang on the path. Earlier
  builds and launches warmed filesystem and driver caches. No cache was
  flushed between samples.

## Build cost

Use a new scratch directory for each series. Replace `build/timing-final`
if it already exists. Time the build command,
including shader generation when applicable, compilation and linking.
Exclude configuration and timestamp updates. Each row repeats the same
order with a fresh configured directory and eight build jobs.

```powershell
$ErrorActionPreference = 'Stop'
$source = "build/timing-final/srcroot"
New-Item -ItemType Directory -Path $source -Force | Out-Null
Copy-Item -Path CMakeLists.txt,src,examples,cmake -Destination $source -Recurse -Force
foreach ($i in 1..5) {
    $dir = "build/timing-final/debug$i"
    cmake -S $source -B $dir -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=OFF | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "Configuration failed" }
    foreach ($edit in 'clean','unchanged','src/main.c','src/graphics/graphics.h') {
        if ($edit.StartsWith("src/")) { (Get-Item -LiteralPath "$source/$edit").LastWriteTime = Get-Date }
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $log = cmake --build $dir --parallel 8 --target olivia
        $sw.Stop()
        if ($LASTEXITCODE -ne 0) { throw "Build failed $log" }
        $compiled = ($log | Select-String 'Building C object').Count
        $linked = ($log | Select-String 'Linking C executable').Count
        $ms = [math]::Round($sw.Elapsed.TotalMilliseconds, 1)
        Write-Output "$i $edit ${ms}ms compiled=$compiled linked=$linked"
        if ($i -eq 1) { $log }
    }
}
```

| Run | Clean (ms) | No change (ms) | `main.c` (ms) | `graphics.h` (ms) |
| --- | ---: | ---: | ---: | ---: |
| 1 | 649.4 | 54.7 | 239.5 | 282.7 |
| 2 | 627.7 | 53.6 | 245.3 | 336.0 |
| 3 | 651.8 | 54.6 | 248.3 | 293.0 |
| 4 | 671.7 | 59.8 | 264.6 | 305.6 |
| 5 | 645.9 | 54.4 | 237.5 | 276.4 |
| Median | 649.4 | 54.6 | 245.3 | 293.0 |
| Range | 627.7–671.7 | 53.6–59.8 | 237.5–264.6 | 276.4–336.0 |

Each clean build compiled five C objects, generated the SPIR-V header and
linked once. The unchanged build skipped all three operations. Touching
`src/main.c` rebuilt that object. Touching `src/graphics/graphics.h` rebuilt
`main.c` and `vulkan.c`. Both changes triggered one link and reused the
generated shader.

## Startup and frame cost

Build the optional [replay](../../benchmarks/benchmark.c) and verify
the game logic. Run one validation pass, then five separate processes
with validation disabled. Leave the window at its default 960 × 540 size.

```powershell
cmake -S . -B build/bench003 -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=RelWithDebInfo -DOLIVIA_BENCHMARK=ON
cmake --build build/bench003 --verbose
ctest --test-dir build/bench003 --output-on-failure --no-tests=error
$env:VK_INSTANCE_LAYERS = 'VK_LAYER_KHRONOS_validation'
$env:VK_LAYER_VALIDATE_SYNC = '1'
.\build\bench003\olivia.exe
Remove-Item Env:VK_INSTANCE_LAYERS,Env:VK_LAYER_VALIDATE_SYNC
foreach ($trial in 1..5) {
    .\build\bench003\olivia.exe
    if ($LASTEXITCODE -ne 0) { throw "Invalid replay $trial" }
}
```

The simulation test passed and the validation run emitted no validation
messages. The replay moves right, up, left and down for 30 frames each,
repeating the pattern with two simulation ticks per frame. It discards
60 warm-up frames, then measures 300 intervals between presentation
returns with a monotonic clock. A skipped draw invalidates the run.
Statistics are calculated after sampling.

All times below are milliseconds. Paired values are the median and
nearest-rank 99th percentile (P99) within the run.

| Run | First present | Frame median / P99 | Host outside waits median / P99 | Fence, acquire and present median / P99 |
| --- | ---: | ---: | ---: | ---: |
| 1 | 154.392 | 0.1510 / 3.3484 | 0.0235 / 0.1815 | 0.1223 / 3.3100 |
| 2 | 159.139 | 0.1431 / 4.0672 | 0.0249 / 0.1754 | 0.1161 / 4.0326 |
| 3 | 157.534 | 0.1469 / 4.0856 | 0.0216 / 0.2002 | 0.1269 / 4.0593 |
| 4 | 151.758 | 0.1481 / 5.9420 | 0.0171 / 0.1736 | 0.1248 / 5.8731 |
| 5 | 157.951 | 0.1406 / 2.7551 | 0.0158 / 0.1486 | 0.1234 / 2.7246 |
| Median across runs | 157.534 | 0.1469 / 4.0672 | 0.0216 / 0.1754 | 0.1234 / 4.0326 |

First present ranged from 151.758 to 159.139 ms. Timing starts inside
`main`, excluding process creation. The host estimate subtracts elapsed
time inside the fence wait, image acquisition and presentation calls from
each interval. Those calls can also do driver work. Separate percentiles
need not add up. A successful presentation request may precede actual
display. GPU execution time, display latency, CPU cycles, allocation counts,
peak memory, cold-cache startup, Linux timing and browser timing were not
measured.
