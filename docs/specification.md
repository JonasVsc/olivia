# Olivia C23 specification

Olivia builds a keyboard-controlled triangle or an orbiting camera
around a static mesh for Windows, Linux and the web. Follow the
[build and run guide](README.md) to verify either game.

## Simulation and input

The [minimal game](../examples/minimal_game/game.c) starts at the center. Left and
right arrows or **A** and **D** move horizontally. Up and down arrows or
**W** and **S** move vertically. Opposing directions cancel per axis.
Holding a direction takes one second of simulation time to reach its edge
from the center. The triangle stays inside the viewport. Its bounding box
is square and spans 12% of the shorter viewport dimension.

In both games the [clock](../src/engine.c) converts elapsed seconds to 120 ticks per
second, retains fractional ticks and caps catch-up at eight ticks per frame.
Nonpositive elapsed times advance zero ticks. A frame with zero width
or height leaves the game unchanged. A [sample](../include/input.h) reports
held directions and new presses. The game buffers presses until the next
tick. A released tap applies to that tick alone. Repeated presses of one
direction before a tick count once. Losing focus clears platform key state.

The caller owns the zero-initialized [triangle state](../examples/minimal_game/game.h).
`game_frame` returns a view into that state with the center and half-extents
in clip space. Read the four floats before the next call. Simulation and
steady-state native drawing use existing storage. The driver and browser
manage their own allocations.

## Mesh viewer

The [camera](../examples/mesh_viewer/game.c) starts at (0, 0, 1.75) m
and looks at the origin with +Y up. **D** or **Right** orbits toward
+X, reaching +X after 120 ticks, −Z after 240 and +Z after 480. **A**
or **Left** reverses the orbit. **W** or **Up** raises the camera and
**S** or **Down** lowers it. Each axis moves 0.75° per tick. Opposing
directions cancel on that axis. Elevation stops at ±75°. The radius
stays at 1.75 m and the mesh stays fixed.

The view-projection transform occupies 16 consecutive 32-bit floats.
Dot each row with `(x, y, z, 1)` in meters to obtain clip coordinates.
The vertical field of view is 60° and aspect is viewport width divided
by height. After division by w, depth runs from 0 at 0.1 m to 1 at 10 m.
The [shader](../src/graphics/mesh.slang) colors positive object-space Z
orange and the rest blue. Both renderers draw indexed triangles, clear
depth to 1 each frame, compare with `less` and write passing depths.

The [sample asset](../examples/mesh_viewer/README.md) uses Blender's
**+Y Up** export and a single indexed primitive. The offline preparer
validates the embedded binary glTF data before writing C. It performs
no further axis conversion. At startup the plaque face is 2 m from
the camera. Its 1 m width projects to 234 ± 2 pixels at 960 × 540.
An upward arrow with a right tab covers its center. After a half turn
the plaque covers the arrow, independent of triangle submission order.

## Game projects and module contract

The [sample project](../examples/minimal_game/CMakeLists.txt) locates
Olivia through `OLIVIA_ROOT`. Include [Olivia.cmake](../cmake/Olivia.cmake)
and call `olivia_add_game` once with `SOURCES`, optional watched `HEADERS`,
an optional `MESH` C file and optional `TEST` (native C) and `WASM_TEST`
(Node.js) paths. Use absolute
paths or paths relative to the source directory. The game sees only
[public headers](../include/olivia.h). Desktop and Wasm link the engine
clock and game objects directly. Implement `olivia_frame` for one instance
with a stable transform address. The desktop renderer and platform objects
are shared by the two executables. Only the editor loads native game code.

Without `MESH`, return four floats for the triangle. With `MESH`, return
the 16-float transform and define `const olivia_mesh olivia_geometry`
in the separate source. CMake links its object into the game and, when
enabled, the test and development module. The editor executable contains
no game data. The geometry descriptor borrows two immutable arrays for
the lifetime of the program or module.

| Array | Required data |
| --- | --- |
| `positions` | Three packed finite floats per vertex, in x, y, z order. `vertex_count` is 1 through 65,535. |
| `indices` | Zero-based `uint16_t` elements below `vertex_count`. `index_count` is positive, divisible by three, with byte length fitting `uint32_t`. |

Supply aligned storage of the declared lengths. Native code trusts the
addresses and lengths. Null arrays, invalid counts, nonfinite positions
or out-of-range indices fail validation. The renderer uploads geometry
once at startup. Each frame supplies only the transform.

For `OLIVIA_MODULE`, export `olivia_query(uint32_t abi)`. Return null for
an unsupported application binary interface (ABI), otherwise return an
immutable descriptor valid through unload. The editor queries ABI 2
(`OLIVIA_MESH_ABI`) first and tries ABI 1 (`OLIVIA_ABI`) on null.
For a mesh return the address of the first member, `base`, of an
`olivia_mesh_api` with a non-null mesh. For a triangle return an
`olivia_api`. Both use the native C calling convention and the same
architecture, types and packing on both sides.
The host checks ABI, nonzero layout ID, both callbacks, state size from
1 byte through 16 MiB and power-of-two alignment up to the alignment of
`double`. Size must be a multiple of alignment. Change the layout ID for
**any** incompatible change, including changes that preserve byte count.

The [session](../src/editor/session.c) owns zeroed storage. `start` receives
the edited triangle center as fractions of available travel from −1
through 1, or two zeros for a mesh. The triangle rounds to the nearest
step. `frame` borrows the storage and returns the matching transform in
it, valid until the next call or replacement. For a visible triangle,
return a center and positive half-extents below 1.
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
The mesh viewer ignores picking and shows the initial pose in **Edit**.
**F5** enables the camera in **Play** and restores its initial pose on exit.

The [worker](../src/editor/reload.c) polls modification times roughly
every 30 ms for up to 256 listed game sources and headers, including
the prepared mesh source when present. Use paths
under 4096 bytes representable by the host file APIs. Keep CMake and
the compiler environment available. Give the editor exclusive build
access. Reconfigure and reopen after changing the file list or engine.
A save triggers `cmake --build . --target olivia_module --config <configuration>`
in that directory. The worker loads a distinct, closed copy of the
resulting DLL or shared object and hands off the latest candidate.
A build, load or validation failure reports diagnostics and leaves the
active session intact. Save again to retry.

Before replacing a module, the editor checks the scene kind and compares
the two meshes by counts and array bytes while both modules are loaded.
A change to the scene kind or geometry requires reopening the project.
Rejection leaves the active game, state and GPU buffers intact.
Between frames in **Play**, a compatible replacement preserves all bytes,
including the clock fraction and pending input. Only after the old calls return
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
For meshes the device also needs a D32 float or D16 UNORM depth
attachment and host-visible coherent buffer memory. Vulkan stores both
geometry arrays in one buffer. Each fenced frame slot owns a depth
image and view recreated with the swapchain.

## Browser

The [web page](../src/platform/web.html.in) starts loading WebAssembly and
initializing WebGPU concurrently. A compatible WebGPU adapter and a secure
context such as HTTPS or localhost are required. The page displays startup
errors and device loss. Reload to restart after a failure.

Each animation frame calls the [Wasm export](../src/platform/web.c)
`frame(elapsed_s, held, pressed, width, height)`. Both masks use left,
right, up and down bits 1, 2, 4 and 8 respectively. Width and height are
canvas pixels. The result is a stable byte offset in the exported memory
for four or sixteen 32-bit floats. The page reuses a single typed view and uniform
buffer, and resets the time reference on visibility changes.
Mesh builds also export `positions()` and `indices()` as stable byte offsets
and `vertex_count()` and `index_count()` as element counts. The page checks
alignment and memory bounds before creating typed views. It uploads the
arrays to separate four-byte-aligned buffers and replaces a canvas-sized
`depth24plus` texture on resize. A zero extent skips drawing.

## Build and tests

The [CMake project](../CMakeLists.txt) requests `c_std_23`, disables C
extensions and builds only the selected platform. Slang compiles the
[triangle](../src/graphics/triangle.slang) and [mesh](../src/graphics/mesh.slang)
shaders to embedded SPIR-V with Vulkan push constants on desktop. Web
builds inline the selected shader as WGSL with a WebGPU uniform binding.
Editing the HTML template leaves shader compilation and
Wasm linking untouched.

| Setting | Effect |
| --- | --- |
| Desktop, `BUILD_TESTING=ON` (default) | CTest runs `olivia_game` without a window. The [triangle test](../examples/minimal_game/test_game.c) covers timing, movement, taps and bounds. The [viewer test](../examples/mesh_viewer/test_game.c) covers projection, orbit, elevation stops, taps and resizing. |
| Web, `BUILD_TESTING=ON` | CTest runs `olivia_wasm` in Node.js for [triangle movement](../examples/minimal_game/wasm.mjs) or [camera and geometry](../examples/mesh_viewer/wasm.mjs), including reuse of Wasm memory. |
| `BUILD_TESTING=OFF` | No test registration or test-only dependencies. |
| Desktop, `OLIVIA_BUILD_EDITOR=ON` (default off) | Adds `olivia_module`, `olivia_editor` and, when testing, [`olivia_session`](../tests/editor.c) for editing, transitions and module validation. |
| Desktop, `OLIVIA_BENCHMARK=ON` (default off) | [Replay](../benchmarks/benchmark.c) scripted movement, warm up for 60 frames, measure 300 frames, print timings and exit. Skipped frames and early termination fail the run. The editor also records up to one million frame timestamps and prints them on exit. |

CTest does not exercise window creation, browser events or GPU drawing.
Use the [interactive checks](README.md) and the [benchmark procedure](benchmarks/README.md)
for those paths.
