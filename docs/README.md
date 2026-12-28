# Olivia C23 project

Olivia runs the [minimal game](../examples/minimal_game/game.c) on Windows
and Linux with Vulkan and in a browser with WebGPU. Move the triangle
with **WASD** or the **arrow keys**. On desktop, press **Escape** or close
the window to exit.

Use a C23 compiler, CMake with C23 support, and `slangc` on your path.
The [build](../CMakeLists.txt) also looks for Slang in the Vulkan SDK.
The [shared shader](../src/graphics/triangle.slang) builds into the desktop
executable or the web page. Run the commands below from the repository root.

## Build and test on Windows

Install the Vulkan SDK and Visual Studio with the C++ desktop tools.
Use a driver with Vulkan 1.3, dynamic rendering and synchronization2.
In a Visual Studio Developer PowerShell with Clang and Ninja on your path,
build the optimized game and run the simulation test.

```powershell
cmake -S . -B build/release -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release
cmake --build build/release
ctest --test-dir build/release --output-on-failure --no-tests=error
.\build\release\olivia.exe
```

For a Visual Studio Debug build with MSVC, run these commands in PowerShell.

```powershell
cmake -S . -B build/vs
cmake --build build/vs --config Debug
ctest --test-dir build/vs -C Debug --output-on-failure --no-tests=error
.\build\vs\Debug\olivia.exe
```

## Build and test on Linux

Use Clang, Ninja, the Vulkan headers and loader, and the X11 development
package. Run the game in an X11 or XWayland session with the same Vulkan
requirements as Windows.

The Linux build was cross-compiled on Windows. Interactive testing on
a Linux desktop remains open.

```sh
cmake -S . -B build/linux -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release
cmake --build build/linux
ctest --test-dir build/linux --output-on-failure --no-tests=error
./build/linux/olivia
```

On either desktop, expect one passing `olivia_game` test. In the game,
check that moving to an edge keeps the whole triangle visible and that
resizing the window preserves its proportions.

## Build and run on the web

Use Clang with the WebAssembly target, `wasm-ld`, Ninja and Node.js. The
[toolchain](../cmake/wasm32.cmake) builds the game directly for wasm32.
The browser handles the canvas, keyboard events and WebGPU calls.
Use the following commands in PowerShell or a POSIX shell.

```sh
cmake -S . -B build/web -G Ninja --toolchain cmake/wasm32.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build/web
ctest --test-dir build/web --output-on-failure --no-tests=error
node tools/serve.mjs build/web
```

Expect one passing `olivia_wasm` test. Open [the local game](http://127.0.0.1:8153/)
in a WebGPU-capable browser and check movement with both sets of keys.
Stop the [local server](../tools/serve.mjs) with **Ctrl+C**. To deploy,
serve only `index.html` and `olivia.wasm` from the same HTTPS directory.
Set the Wasm response type to `application/wasm`.

## Open an independent game in the editor

Use a trusted checkout and a separate build directory per project. Run
these commands from Olivia in Developer PowerShell with Clang, Ninja and
the SDK available. Choose a new destination for the copy.

```powershell
$game = Join-Path $env:TEMP "my-olivia-game"
Copy-Item examples/minimal_game $game -Recurse
cmake -S $game -B build/my-editor -G Ninja "-DOLIVIA_ROOT=$pwd" -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=RelWithDebInfo -DOLIVIA_BUILD_EDITOR=ON
cmake --build build/my-editor
ctest --test-dir build/my-editor --output-on-failure --no-tests=error
.\build\my-editor\olivia_editor.exe build/my-editor
```

Expect two passing tests, `olivia_game` and `olivia_session`. On Linux,
use the same CMake options with absolute paths to the game and Olivia,
then run `./build/my-editor/olivia_editor build/my-editor`. From either system
you can also configure the bundled example with `-S .` and omit
`OLIVIA_ROOT`. Pass the configured build directory to the editor. Use
the same configuration and native ABI for editor and project.

1. Drag the triangle left in **Edit**. Look for **Selected** in the title.
2. Press **F5**. In **Play**, hold **Right**. Have an agent change
   `const int speed = 1;` to `const int speed = 2;` in the copy of
   `game.c` and save while you move. Reverse direction at an edge.
3. Check the terminal for `Reloaded Play` and the new speed. Introduce
   a syntax error, check that movement continues, then fix and save again.
4. Press **F5** to restore the edited position. Restore speed 1 for the
   sample tests. Edits to the position last until you close the window.

For deployment, configure the same project in a new directory without
`OLIVIA_BUILD_EDITOR`. For WebAssembly use the absolute path to Olivia's
`cmake/wasm32.cmake` with `--toolchain`. See the [module contract](specification.md#game-projects-and-module-contract)
and [measurements](benchmarks/2026-12-28-editor.md).

## Check behavior and performance

- Read the [specification](specification.md) for hardware requirements,
  timing, input, build options and test coverage.
- See the [benchmark reports](benchmarks/README.md) for build, startup
  and frame measurements, including how to reproduce them.
- Use the [C23 task log](tasks/README.md) to find completed work and its
  verification results.
- Follow the [roadmap](roadmap.md) for the delivery sequence and the
  [Task 004 implementation plan](plans/004.md).
