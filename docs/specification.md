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
**+Y Up** export and a single indexed primitive. The offline compiler
validates the embedded binary glTF data before writing a mesh. It performs
no further axis conversion. At startup the plaque face is 2 m from
the camera. Its 1 m width projects to 234 ± 2 pixels at 960 × 540.
An upward arrow with a right tab covers its center. After a half turn
the plaque covers the arrow, independent of triangle submission order.

## Compiled mesh assets

Register a mesh with `olivia_add_mesh(marker marker.glb)` before calling
`olivia_add_game` with `MESH_ASSET marker`. Use unique names matching
`[a-z][a-z0-9_]*`. The name identifies the output even if two paths
share a basename. The [CMake rules](../cmake/Olivia.cmake) require Node.js
for this option. The `olivia_assets` target prepares all registered
meshes without building C or shaders. The game depends only on its selected
mesh. Outputs are `desktop-<name>.omesh` or `web-<name>.omesh` in the
build directory, under the configuration for multi-configuration builds.
To keep the asset and executable together, desktop `MESH_ASSET` builds
use this location for `olivia` and `test_mesh_file` even when the project
sets a general or per-configuration runtime output directory.

The [compiler](../tools/mesh.mjs) takes a target (`desktop` or `web`),
an input GLB path and an output path. Both targets currently use the
same layout. The [export subset](../examples/mesh_viewer/README.md#export-the-source)
allows up to 3 MiB, one untransformed mesh node, one indexed triangle
primitive and two packed buffer views. Position extrema must agree
with the accessor bounds. The compiler preserves vertex order, triangle
order and winding. An unsupported layout or invalid input fails the build
without replacing the previous output. Inputs, compiler and settings
are timestamp dependencies. Rechecking identical data preserves the
output timestamp. On generators other than Ninja, a [timestamp check](../cmake/mesh.cmake)
can still run when an input is newer than an unchanged result. It skips
Node.js after a successful check until a dependency changes or the output
goes missing. A changed result replaces the file by renaming a
completed temporary file in the same directory.
Keep inputs stable during a build. The compiler rechecks file identity,
size and modification time before publication and fails if it detects
a concurrent save. Finish the edit and rerun the build in that case.

All numeric fields use little-endian byte order. The exact file length
is `20 + 12V + 2I` bytes without padding or trailing data.

| Byte offset | Type | Required value |
| --- | --- | --- |
| 0 | Four ASCII bytes | `OMSH` |
| 4 | uint32 | Version 1 |
| 8 | uint32 | Layout 1 |
| 12 | uint32 | Vertex count V, 1 through 65,535 |
| 16 | uint32 | Index count I, a positive multiple of three up to 1,048,576 |
| 20 | 3V binary32 values | Finite xyz triples in meters |
| 20 + 12V | I uint16 values | Zero-based indices below V |

The standalone [reader](../src/mesh_file.c) opens the selected file
[beside the executable](../src/platform/asset.c) once at startup.
Linux requires `/proc/self/exe`. Keep the executable and asset paths
under 4,096 UTF-16 code units on Windows or 4,096 bytes on Linux.
The reader checks the header, counts and exact length before allocating
the payload. It decodes and validates the arrays before upload and frees
them after graphics initialization or on failure. A missing or invalid
file reports its path and cause on standard error and exits unsuccessfully
before opening the window. No source files or tools are needed at runtime.

The compiler's `c` target validates a prepared file and emits C in the
build tree for the development module, native tests and Wasm. These
consumers link static storage valid until unload or exit. The web
deployment consists of `index.html` and `olivia.wasm` alone.

## Game projects and module contract

The [sample project](../examples/minimal_game/CMakeLists.txt) locates
Olivia through `OLIVIA_ROOT`. Include [Olivia.cmake](../cmake/Olivia.cmake)
and call `olivia_add_game` once with `SOURCES`, optional watched `HEADERS`,
an optional `MESH` C file or `MESH_ASSET` name and optional `TEST`
(native C) and `WASM_TEST` (Node.js) paths. Use absolute
paths or paths relative to the source directory. The game sees only
[public headers](../include/olivia.h). Desktop and Wasm link the engine
clock and game objects directly. Implement `olivia_frame` for one instance
with a stable transform address. The desktop renderer and platform objects
are shared by the two executables. Only the editor loads native game code.

Without a mesh, return four floats for the triangle. Both mesh options
require the 16-float transform. With `MESH`, define
`const olivia_mesh olivia_geometry` in the separate source.
CMake links its object into the game and, when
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
the explicit `MESH` source when present. It excludes GLBs, compiled
assets and generated C. Rebuild and reopen for geometry changes. Use paths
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
| `MESH_ASSET`, `BUILD_TESTING=ON` | Adds [`olivia_mesh_compiler`](../tests/mesh.mjs) for conversion, malformed input and publication. Desktop also runs [`olivia_mesh_file`](../tests/mesh_file.c) for validation and comparison with embedded arrays. Web tests receive the binary path after the Wasm path for the same comparison. |
| `BUILD_TESTING=OFF` | No test registration or test-only dependencies. |
| Desktop, `OLIVIA_BUILD_EDITOR=ON` (default off) | Adds `olivia_module`, `olivia_editor` and, when testing, [`olivia_session`](../tests/editor.c) for editing, transitions and module validation. |
| Desktop, `OLIVIA_BENCHMARK=ON` (default off) | [Replay](../benchmarks/benchmark.c) scripted movement, warm up for 60 frames, measure 300 frames, print timings and exit. Skipped frames and early termination fail the run. The editor also records up to one million frame timestamps and prints them on exit. |

CTest does not exercise window creation, browser events or GPU drawing.
Use the [interactive checks](README.md) and the [benchmark procedure](benchmarks/README.md)
for those paths.
