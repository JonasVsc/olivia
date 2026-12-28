# Olivia C23 specification

Olivia builds a keyboard-controlled triangle for Windows, Linux and the web.
Follow the [build and run guide](README.md) to verify the game on each target.

## Simulation and input

The [game](../examples/minimal_game/game.c) starts at the center. Left and
right arrows or **A** and **D** move horizontally. Up and down arrows or
**W** and **S** move vertically. Opposing directions cancel per axis.
Holding a direction takes one second of simulation time to reach its edge
from the center. The triangle stays inside the viewport. Its bounding box
is square and spans 12% of the shorter viewport dimension.

The [clock](../src/engine.c) converts elapsed seconds to 120 ticks per
second, retains fractional ticks and caps catch-up at eight ticks per frame.
Nonpositive elapsed times advance zero ticks. A frame with zero width
or height leaves the game unchanged. A [sample](../include/input.h) reports
held directions and new presses. The game buffers presses until the next
tick. A released tap applies to that tick alone. Repeated presses of one
direction before a tick count once. Losing focus clears platform key state.

The caller owns the zero-initialized [game state](../examples/minimal_game/game.h).
`game_frame` returns a view into that state with the center and half-extents
in clip space. Read the four floats before the next call. Simulation and
steady-state native drawing use existing storage. The driver and browser
manage their own allocations.

## Game projects and module contract

The [sample project](../examples/minimal_game/CMakeLists.txt) locates
Olivia through `OLIVIA_ROOT`. Include [Olivia.cmake](../cmake/Olivia.cmake)
and call `olivia_add_game` once with `SOURCES`, optional watched `HEADERS`
and optional `TEST` (native C) and `WASM_TEST` (Node.js) paths. Use absolute
paths or paths relative to the source directory. The game sees only
[public headers](../include/olivia.h). Desktop and Wasm link the engine
clock and game objects directly. Implement `olivia_frame` for one instance
with a stable transform address. The desktop renderer and platform objects
are shared by the two executables. Only the editor loads native game code.

For `OLIVIA_MODULE`, export `olivia_query(uint32_t abi)`. Return null for
an unsupported application binary interface (ABI), otherwise return an
immutable descriptor valid through unload. ABI 1 uses the native C calling
convention and the same architecture, types and packing on both sides.
The host checks ABI, nonzero layout ID, both callbacks, state size from
1 byte through 16 MiB and power-of-two alignment up to the alignment of
`double`. Size must be a multiple of alignment. Change the layout ID for
**any** incompatible change, including changes that preserve byte count.

The [session](../src/editor/session.c) owns zeroed storage. `start` receives
the edited center as fractions of available travel from −1 through 1.
The sample rounds to the nearest step. `frame` borrows the storage and
returns four floats in it, valid until the next call or replacement.
For a visible viewport, return a center and positive half-extents below 1.
A zero-time idle call must render without advancing. Keep only values in
state. Never store module addresses or pointers there, retain host storage,
register callbacks elsewhere, launch background work or transfer ownership
through the ABI. Query may run on the build thread. Game callbacks run
synchronously on the window thread. Use trusted native code only. The
loader cannot isolate crashes or detect false layout declarations.

## Editor

The [editor](../src/editor/main.c) opens the existing module listed in
`olivia-<configuration>.txt` under the supplied build directory. Build
before launching. Missing or invalid initial modules fail startup.
In **Edit**, press inside the triangle to select it, or outside to clear
selection. Dragging retains the grab offset and clamps travel. Release
or focus loss ends dragging. An **F5** press starts fresh state at the
edited position or stops Play and restores it. Repeating a held key does
not toggle again. Both modes reuse the same window and Vulkan resources.

The [worker](../src/editor/reload.c) polls modification times roughly
every 30 ms for up to 256 listed game sources and headers. Use paths
under 4096 bytes representable by the host file APIs. Keep CMake and
the compiler environment available. Give the editor exclusive build
access. Reconfigure and reopen after changing the file list or engine.
A save triggers `cmake --build . --target olivia_module --config <configuration>`
in that directory. The worker loads a distinct, closed copy of the
resulting DLL or shared object and hands off the latest candidate.
A build, load or validation failure reports diagnostics and leaves the
active session intact. Save again to retry.

Between frames, a compatible replacement preserves all bytes, including
the clock fraction and pending input. Only after the old calls return
can the worker unload the previous image. A change to layout ID, size
or alignment during Play queues a valid replacement until Edit. The
title requests a restart. Stop with **F5**, then press **F5** again for
a fresh session. A newer accepted candidate supersedes a queued one.

## Desktop

The [entry point](../src/main.c) opens a resizable window with a requested
960 × 540 client area. [Win32](../src/platform/windows.c) and
[Xlib](../src/platform/linux.c) supply input, monotonic time and a Vulkan
surface. The event loop waits while minimized or unmapped. **Escape** or
the window close control ends normal play with a successful exit.
Window creation, graphics initialization and unrecoverable draw failures
produce a nonzero exit.

The [Vulkan renderer](../src/graphics/vulkan.c) uses the first compatible
device in enumeration order. It requires Vulkan 1.3, dynamic rendering,
synchronization2, a queue that supports both graphics and presentation,
and a swapchain supporting BGRA8 or RGBA8 UNORM with the sRGB nonlinear
color space. It uses FIFO presentation, two frame slots and a presentation
semaphore per swapchain image. Resizing or an out-of-date surface triggers
swapchain recreation. An acquisition timeout skips the draw.

## Browser

The [web page](../src/platform/web.html.in) starts loading WebAssembly and
initializing WebGPU concurrently. A compatible WebGPU adapter and a secure
context such as HTTPS or localhost are required. The page displays startup
errors and device loss. Reload to restart after a failure.

Each animation frame calls the [Wasm export](../src/platform/web.c)
`frame(elapsed_s, held, pressed, width, height)`. Both masks use left,
right, up and down bits 1, 2, 4 and 8 respectively. Width and height are
canvas pixels. The result is a stable byte offset in the exported memory
for four 32-bit floats. The page reuses a single typed view and uniform
buffer, and resets the time reference on visibility changes.

## Build and tests

The [CMake project](../CMakeLists.txt) requests `c_std_23`, disables C
extensions and builds only the selected platform. Slang compiles the same
[vertex and fragment entry points](../src/graphics/triangle.slang) to
embedded SPIR-V with Vulkan push constants or inline WGSL with a WebGPU
uniform binding. Editing the HTML template leaves shader compilation and
Wasm linking untouched.

| Setting | Effect |
| --- | --- |
| Desktop, `BUILD_TESTING=ON` (default) | CTest runs [`olivia_game`](../examples/minimal_game/test_game.c) without opening a window. It checks tick accumulation, pause limits, movement, taps, resizing and boundaries. |
| Web, `BUILD_TESTING=ON` | CTest runs [`olivia_wasm`](../examples/minimal_game/wasm.mjs) in Node.js. It checks movement, tap duration, bounds and reuse of Wasm memory. |
| `BUILD_TESTING=OFF` | No test registration or test-only dependencies. |
| Desktop, `OLIVIA_BUILD_EDITOR=ON` (default off) | Adds `olivia_module`, `olivia_editor` and, when testing, [`olivia_session`](../tests/editor.c) for editing, transitions and module validation. |
| Desktop, `OLIVIA_BENCHMARK=ON` (default off) | [Replay](../benchmarks/benchmark.c) scripted movement, warm up for 60 frames, measure 300 frames, print timings and exit. Skipped frames and early termination fail the run. The editor also records up to one million frame timestamps and prints them on exit. |

CTest does not exercise window creation, browser events or GPU drawing.
Use the [interactive checks](README.md) and the [benchmark procedure](benchmarks/README.md)
for those paths.
