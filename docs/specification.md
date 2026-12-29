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
The [marker shader](../src/graphics/mesh.slang) colors positive object-space Z
orange and the rest blue. Both renderers draw indexed triangles, clear
depth to 1 each frame, compare with `less` and write passing depths.

The [sample asset](../examples/mesh_viewer/README.md) uses Blender's
**+Y Up** export and a single indexed primitive. The offline compiler
validates the embedded binary glTF data before writing a mesh. It performs
no further axis conversion. With the initial placement the plaque face is 2 m from
the camera. Its 1 m width projects to 234 ± 2 pixels at 960 × 540.
An upward arrow with a right tab covers its center. After a half turn
the plaque covers the arrow, independent of triangle submission order.

## Persistent scenes

With `VIEWER_SCENE=ON` (default off), the viewer selects
[`marker.oscene`](../examples/mesh_viewer/marker.oscene) or, with
`VIEWER_PBR=ON`, [`reference.oscene`](../examples/mesh_viewer/reference.oscene).
Each starts with **Root** (ID 1) and two children, **Offset** (ID 2)
at (0.20, 0, 0) m and **Marker** or **Reference** (ID 3) at the origin.
All scales start at 1.

### Scene format

The [decoder](../src/scene.c) accepts exactly 48 header bytes and one
40-byte record per node. Integers are unsigned 32-bit values. Floats are
IEEE 754 binary32. Both use little-endian byte order. Text fields contain
nonempty ASCII followed by a zero byte and zero padding to the field size.

| Header offset | Field |
| --- | --- |
| 0 | Four literal bytes `OSCN` |
| 4 | Version 1 |
| 8 | Node count, 2 through 8 |
| 12 | ID of the single mesh leaf |
| 16 | 32 bytes for the registered asset name, matching the selected `MESH_ASSET` |

| Record offset | Field |
| --- | --- |
| 0 | Unique nonzero node ID |
| 4 | Parent group ID, or zero for the single root |
| 8 | 16 bytes for the node name |
| 24 | Three floats for local X, Y and Z in meters |
| 36 | One float for positive uniform scale |

Node names are unique ignoring ASCII case. Use letters, digits,
underscores, hyphens, apostrophes and interior spaces. Every node except
the mesh is a group. Every parent chain must reach the root regardless
of record order. Missing links, cycles and invalid fields reject the scene.
Save preserves IDs and record order. The file excludes derived values,
selection, camera pose and simulation state.

### Placement and drawing

The root's world transform equals its local transform. For each child,
multiply parent world scale by local scale. Add local XYZ multiplied
by parent world scale to parent world XYZ. Local and world components
must be finite, each coordinate in [−1000, 1000] m and each scale in
[0.01, 100]. Reparenting keeps local values unchanged.

The editor, Blender preview and both runtimes multiply the game's camera matrix by the
mesh world transform in separate storage. They pass the resulting
matrix and, for PBR, `(world_eye − world_position) / world_scale`
followed by 1. Translation and positive uniform scale preserve the
directions of normals and the directional light. The game camera and
uploaded mesh remain unchanged.

## Physically based rendering

With `VIEWER_PBR=ON`, the [viewer](../examples/mesh_viewer/CMakeLists.txt)
selects [reference.glb](../examples/mesh_viewer/reference.glb). The camera
adds four floats to the matrix, the world-space eye in meters followed by
1. The [shared Slang shader](../src/graphics/pbr.slang) uses object-space
positions and eye with interpolated, renormalized normals. Both renderers cull back
faces with counterclockwise fronts and retain the indexed depth test.

- Multiply the linear base color factor by the sRGB-decoded color map.
  Multiply roughness by the green channel and metallic by the blue
  channel of the linear data map. A missing map supplies white. Ignore
  texture alpha. Use repeat addressing and linear filtering within and
  between mip levels.
- Use a white directional light of intensity 3 pointing from each
  surface toward normalized (1, 1, 2). Indirect illumination is zero.
  When the normal faces away from the light or the eye, output black.
- Use the GGX distribution with `alpha = max(0.045, roughness)²`,
  separable Smith masking and Schlick Fresnel F. The normal-incidence
  reflectance interpolates from 0.04 to base color by metallic.
  Add the specular term to Lambert diffuse scaled by
  `(1 − F) × (1 − metallic)`. Multiply by light intensity and the
  clamped cosine of the light angle.
- Use exposure 1. Map each channel x to `x / (1 + x)`, then encode
  sRGB once for an opaque UNORM output. The clear color is (5, 7, 14)
  in 8-bit RGB. It contributes no lighting.

At 960 × 540 with the initial placement, the [reference check](../tests/reference.mjs) expects
teal ceramic on the left, copper of roughness 0.25 in the middle
and 0.75 on the right. At y = 164, the rough reflection spans more
pixels with red above 150. All 16 chart probes must agree with the
independent calculation within 3 levels per channel. Against the
standalone game, the editor in **Play**, browser and native-size Blender preview must each meet that RGB
tolerance at 99% or more of the foreground pixels in either image.

## Blender viewport preview

The [Blender 5.3 script](../tools/blender.py) registers **Olivia** as a
session render engine. **Refresh** in **Render Properties > Olivia Preview**
uses the last exported GLB and saved scene. It does not export edits,
track unsaved placement, orbit with the Blender camera or provide a
final render. Use **File > Export > Export to Olivia** or
[Auto Export on Save](#live-asset-replacement) for mesh and material
edits. Save placement in Olivia Editor. Refresh after either change.

Select a trusted desktop build of the [viewer](../examples/mesh_viewer/CMakeLists.txt)
with `VIEWER_SCENE=ON`. The configuration must match the single build
type or one of the generator's configurations. The active marker or
reference profile must select the GLB and scene beside the open
`.blend` with the same stem. The build path is session state.
Only one refresh can run at a time. Use separate directories for
the preview build and any running editor.

The operator builds only `olivia_preview` and its dependencies, then
runs [the helper](../src/preview.c) with a new, temporary output path.
It loads the same packaged `.omesh` and `.oscene` as the game. It calls
`olivia_frame` at 960 × 540 with zero elapsed time and no input, then
`scene_draw` for the matrix and PBR eye. It uses the [desktop Vulkan
renderer](../src/graphics/vulkan.c) with a graphics queue, depth and an
RGBA8 UNORM color attachment supporting transfer reads. It needs no
surface, swapchain or presentation queue. A copy to coherent host memory
completes before the CPU reads the pixels.

On success the helper writes exactly 2,073,600 bytes of tightly packed,
top-down display RGBA8 with opaque alpha. A failed build, nonzero exit
or wrong byte count retains the previous frame, marked stale. The
panel reports the failure and the system console gives the details.
Correct the input and refresh again.

In **Rendered** shading, the viewport uploads each new image once.
It centers the image at native size or scales it down proportionally.
The preview uses the [same lighting and sRGB encoding](#physically-based-rendering).
For the sample scenes it temporarily selects **Raw** with neutral
exposure, gamma and look, disabling curves, white balance and dithering.
Switching engines or unregistering restores the original color controls.
Saving the file preserves the prior engine and color settings. Loading
another file clears the frame and build selection.

## Compiled mesh assets

Register a mesh with `olivia_add_mesh(marker marker.glb)` before calling
`olivia_add_game` with `MESH_ASSET marker`. Use unique names matching
`[a-z][a-z0-9_]*`. The name identifies the output even if two paths
share a basename. The [CMake rules](../cmake/Olivia.cmake) require Node.js
for this option. Use Node.js 22.2 or later for PBR and mesh compiler
tests, which check PNGs with [`zlib.crc32`](https://nodejs.org/download/docs/v22.14.0/api/zlib.html#zlibcrc32data-value).
The `olivia_assets` target prepares all registered
meshes without building C or shaders. The game depends only on its selected
mesh. Outputs are `desktop-<name>.omesh` or `web-<name>.omesh` in the
build directory, under the configuration for multi-configuration builds.
To keep the asset and executable together, desktop `MESH_ASSET` builds
use this location for `olivia` and `test_mesh_file` even when the project
sets a general or per-configuration runtime output directory.

For version 1 the [compiler](../tools/mesh.mjs) takes a target (`desktop` or `web`),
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

All numeric fields use little-endian byte order. The version 1 length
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
The reader checks the header, counts and length bounds before allocating
the payload. It checks the exact sizes, layout and arrays before upload and frees
them after graphics initialization or on failure. A missing or invalid
file reports its path and cause on standard error and exits unsuccessfully
before opening the window. No source files or tools are needed at runtime.

The compiler's `c` target validates a prepared file and emits C in the
build tree for embedded development modules, native tests and Wasm. These
consumers link static storage valid until unload or exit. The web
deployment consists of `index.html` and `olivia.wasm` alone.

### Textured mesh format

Register `olivia_add_mesh(reference reference.glb PBR)` and select it
with `MESH_ASSET reference`. This selects `desktop-pbr` or `web-pbr`,
version 2 and the `OLIVIA_PBR` definition for the game, its test and
module. The game rejects a standalone file of the other layout.

The [PBR compiler](../tools/pbr.mjs) accepts a GLB of at most 36 MiB
with one scene and one untransformed mesh node. Supply 1–256 indexed
triangle primitives with packed float32 `POSITION`, `NORMAL` and
`TEXCOORD_0` and uint16 indices. Each accessor fills a separate view
with no stride or accessor offset. Use consecutive, four-byte-aligned
views in one embedded buffer. Position extrema must match. The compiler
concatenates vertices in primitive order, rebases indices and preserves
winding. The version 1 count limits apply to the totals.

Each primitive names an opaque single-sided material with optional
metallic-roughness factors, base color and the two maps above. Defaults
are unit factors, UV set zero, repeat and trilinear sampling. Unsupported
material fields, extensions, images or sampler settings fail preparation
with the material name or index. The compiler sees exported data only.
See the [source checks](../examples/mesh_viewer/README.md#export-the-pbr-scene).

The [PNG reader](../tools/png.mjs) accepts embedded non-interlaced RGB8
or RGBA8 with power-of-two dimensions from 1 to 2,048. It checks chunk
checksums and bounds the inflated scanlines. Between IHDR and the
1–4,096 IDAT chunks, it accepts one each of `cICP`, `iCCP`, `sRGB`,
`gAMA`, `cHRM`, `eXIf`, `oFFs` and `pHYs`. It ignores their contents.
IEND terminates the file. Each image and color space pair produces
one RGBA8 chain. Supply alpha 255 for RGB. Average 2 × 2 neighborhoods
in linear light, clamp each halved dimension to at least one and store
color RGB as sRGB. Round each level to bytes before the next reduction.

Version 2 begins with `OMSH`, version 2, layout 2, V and I at the same
offsets as version 1. Append little-endian uint32 draw count D (1–256)
and texture count T (0–256) at offsets 20 and 24. The following blocks
start at byte 28 and have no padding or trailing data.

| Bytes | Contents in order |
| --- | --- |
| 12V | Finite binary32 xyz triples |
| 20V | Five finite binary32 values per vertex, normal xyz of length 0.99–1.01 and UV with upper-left origin |
| 40D | Four uint32 values per draw (first index, count, base map, data map), then six binary32 factors (RGBA, metallic, roughness) in [0, 1], alpha 1 |
| 20T | Five uint32 values per texture (width, height, level count, sRGB flag, byte count) |
| Up to 32 MiB | Texture bytes in descriptor order, top row first, largest level first |
| 2I | Zero-based uint16 indices below V |

Draws partition the indices in order into nonempty triangle ranges.
Map indices are zero-based below T or `UINT32_MAX` for absent. Base
maps require flag 1 and data maps flag 0. The compiler emits every level
down to 1 × 1. Readers also accept level zero alone. Byte counts must
match the declared levels exactly.

## Game projects and module contract

The [sample project](../examples/minimal_game/CMakeLists.txt) locates
Olivia through `OLIVIA_ROOT`. Include [Olivia.cmake](../cmake/Olivia.cmake)
and call `olivia_add_game` once with `SOURCES`, optional watched `HEADERS`,
an optional `MESH` C file or `MESH_ASSET` name, optional [`UI`](#shared-gui)
and optional `TEST`
(native C) and `WASM_TEST` (Node.js) paths. Use absolute
paths or paths relative to the source directory. The game sees only
[public headers](../include/olivia.h). Desktop and Wasm link the engine
clock and game objects directly. Implement `olivia_frame` for one instance
with a stable transform address. The desktop renderer and platform objects
are shared by the two executables. Only the editor loads native game code.

The optional `SCENE <path>` argument requires `LIVE_ASSET` and a registered
`MESH_ASSET` name of at most 31 characters. The project owns the scene.
Desktop builds of `olivia` copy it as `<name>.oscene` beside the executable
for the selected configuration. A scene edit alone updates the copy
without compiling or linking. Start the game again to load the copy.
Missing or invalid scenes fail desktop startup with a path and diagnostic.
Wasm builds [embed the scene bytes](../cmake/scene.cmake) in generated C
and relink on changes. Like the mesh rules, both use file timestamps.
Update the timestamp after restoring an older input.

Without a mesh, return four floats for the triangle. Return 20 for a
PBR asset and 16 for any other mesh. Embedded PBR builds define
`const olivia_pbr olivia_surface` with immutable geometry, attributes,
draws and textures matching the version 2 blocks. With `MESH`, define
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
once at startup. Each frame supplies the transform and optional UI output.

For `OLIVIA_MODULE`, export `olivia_query(uint32_t abi)`. Return null for
an unsupported application binary interface (ABI), otherwise return an
immutable descriptor valid through unload. With `MESH_ASSET` and
`LIVE_ASSET` in `olivia_add_game`, CMake defines `OLIVIA_LIVE_ASSET`
for the module and omits the embedded geometry. The editor requests
only ABI 4 (`OLIVIA_ASSET_ABI`). Return `&descriptor.base` from an
[`olivia_asset_api`](../include/olivia.h). Set `frame_floats` to 16
for version 1 or 20 for version 2 and provide at least that many floats
of state storage. A mismatch rejects the module. The editor owns the
asset independently of the module. This option leaves desktop game,
native test and web asset packaging unchanged.

Otherwise the editor tries ABI 3
(`OLIVIA_PBR_ABI`), 2 (`OLIVIA_MESH_ABI`) and 1 (`OLIVIA_ABI`) in
order until a query returns a descriptor. For PBR return the address
of `olivia_pbr_api.base` with a non-null surface and state of at least
80 bytes. The PBR viewer uses layout ID 2.
For a mesh return the address of the first member, `base`, of an
`olivia_mesh_api` with a non-null mesh. For a triangle return an
`olivia_api`. All use the native C calling convention and the same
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

## Shared GUI

The [C23 core](../src/ui/core.c) prepares screens for the editor, linked
desktop games, WebAssembly and the [launcher screen](#launcher-screen).
The editor owns its [workspace](#editor-workspace). In **Play**
it displays the game's screen in a separate context. The optional
[viewer HUD](../examples/mesh_viewer/hud.c) shows azimuth in degrees.
**Reset view** clears both angles, pending movement and the fractional
tick before the next simulation step. The Blender preview omits UI.

### Screen definitions

Pass `UI` to `olivia_add_game` and list the provider in the game's
`SOURCES`. Implement [`olivia_ui_query`](../include/ui.h) for
`OLIVIA_UI_ABI` 1 in linked and module builds. It returns an immutable
screen and two callbacks, or null for an unsupported version. The host
copies the nodes and inline labels. An absent module export means no
game screen. An invalid exported provider rejects the candidate before
session replacement. The four simulation interfaces keep their original
layouts. Compatible replacements keep game state and focus on a matching
control key and kind. Rebuild the editor to change the inspector.

| Field | Contract |
| --- | --- |
| Screen | 1–128 nodes in paint order and 0–32 numeric slots. Each pair of control ID and object ID is unique. The control ID is nonzero. Containers use object zero. |
| Parent | Zero selects the viewport. Otherwise name an earlier column, row or layer by ID. Layers position children relative to their padded origin. |
| Layout | Use integer design pixels in 0–65,535. Zero size fills the available axis. Rows and columns divide space left after padding, fixed sizes and gaps among flexible children in order. Ancestors clip descendants. |
| Label | Up to 47 bytes followed by a zero. Use the [bitmap glyphs](../src/ui/font.c). Unsupported bytes display a question mark. Scene names retain their existing restrictions. |
| Color | Use display-space `0xAARRGGBB` with straight alpha or zero for the style default. |
| Binding | Only numbers have a nonzero value slot. Slot 1 uses element 0 of the signed hundredths array. Only buttons have a nonzero action code. |

The frame thread calls `act` on activation before simulation and `read`
after simulation. A module borrows the current state for the call.
Linked providers receive null and share the game's own instance.
Return all declared values in order. Keep storage and callback addresses
out of game state. See the [editing example](README.md#edit-a-game-screen-in-c23).

### Interaction and drawing

The topmost button under a press receives one action using the clipped
bounds, inclusive at the top and left and exclusive at the bottom and
right. The input sample retains one press position per frame independently
of later movement. Release ends capture. **Tab** cycles visible buttons in
declaration order and **Enter** activates focus. Focus loss cancels
interaction. A size or mode transition discards stale clicks. Zero extent
produces no draws. Direction keys remain available for gameplay.

The core retains layout and ordered quads in host storage. Both renderers
draw visible UI after the scene with depth testing disabled. Each glyph
uses one instance and a [shared shader](../src/graphics/ui.slang) reads
the packed font rows. Solid fills and glyphs share one draw. Vulkan
reuses mapped instance data per fenced frame slot and WebGPU reuses one
queue-ordered buffer. Unchanged content reuses the last upload.

UI-enabled Wasm exports `ui_event(kind, x, y)` for move, press, release,
Tab, Enter and cancel (1–6). Coordinates use canvas pixels. `ui_atlas()`
returns the offset of 128 × 8 unsigned 32-bit rows. `ui_data()` returns
a stable offset to a 32-bit generation and count followed by up to 8,192
24-byte instances. Each has four signed 32-bit bounds, an unsigned color
and packed glyph data. The [page](../src/platform/ui.js) checks memory
ranges and count before upload. Test builds also export `ui_bounds(id,
object)` for a clipped rectangle, or zero for an unknown key.

## Project launcher

The optional [launcher](../src/launcher/launcher.c) manages one local
projects folder at a time. **Choose projects folder…** and **Open
existing…** use the [Windows folder dialog](../src/launcher/native_win.c)
or the [Linux desktop portal](../src/launcher/native_linux.c) with
`directory=true` and FileChooser version 3 or newer. Canceling retains
the folder and selection. If the picker fails, the launcher reports
the error and leaves the controls available for another attempt.

### Launcher screen

Both desktop executables and the [windowless test](README.md#test-the-olivia-ui-launcher-screen-without-a-window)
use the same [C23 screen](../src/launcher/screen.c) and project controller.
The [Win32 host](../src/launcher/ui_win.c) draws directly in the client
area with GDI. The [GTK 3 host](../src/launcher/ui_linux.c) uses one
focusable drawing area with Cairo and Pango. Each host sends ordered
events through the [private screen interface](../src/launcher/screen.h)
on the UI thread. The host measures and draws with the same font, sends
the client size on resize, scale or font changes and consumes clipped
fills and UTF-8 runs synchronously in logical client pixels. Painting
runs no project actions.

The screen uses one Olivia UI tree for layout, input and drawing. Each
enabled target is a button. Disabled targets are inert labels and leave
keyboard focus unchanged when clicked. The
[controls](../src/ui/controls.c) draw text, selection and caret after
each item's solid quads. The host redraws on a screen request even when
the quad generation stays unchanged. The game provider and its 47-byte
labels retain ABI 1.

- Initial focus goes to the list when a projects folder exists and to
  **Choose projects folder…** otherwise. **Tab** and **Shift+Tab** cycle
  through visible enabled targets. Releasing over the pressed control
  activates it. A resize, refresh or loss of focus cancels capture.
  The screen ignores pointer and keyboard input until focus returns.
  Zero width or height suppresses drawing and interaction.
- **New project** accepts a single line of up to 4,095 UTF-8 bytes.
  Windows joins UTF-16 surrogate pairs before conversion. GTK forwards
  text committed by its input method. **Ctrl+V** and **Shift+Insert**
  request clipboard text only when the name field has focus and accepts
  edits. GTK delivers the paste before later keys and clicks. Losing
  focus or changing the layout cancels outstanding clipboard input.
  A malformed, multiline, embedded-null or oversized commit leaves the
  name and selection intact. Click or use the arrows, **Home** and
  **End** to position the caret. Hold **Shift** to select or use
  **Ctrl+A**. **Backspace** and **Delete** remove the selection or one
  Unicode scalar. **Enter** submits the original name when the controller
  accepts the destination. Filesystem operations use the original paths.
- The list occupies one focus target. Only visible rows request names.
  Click a row or use the arrow and page keys to select. **Enter** opens
  the selection. Repeated activation keys have no effect. Scroll long
  paths with the wheel, **Left**, **Right**, **Home** or **End**.
- Scroll the log by line or page, use **Ctrl+Home** or **Ctrl+End** for
  the first or last page and **Shift** with the wheel for horizontal
  scrolling. New output follows the end while on the last page. Malformed
  bytes, including partial characters at the 32 KiB boundary, display
  as U+FFFD without changing controller output.
- Synchronous dialogs block reentrant input, refresh, polling and close.
  While busy, the screen disables project actions and name editing.
  A close request hides the window. Keep sending 75 ms timer events even
  when a poll returns no output. Stop the controller after the idle quit
  request and before destroying the owner.

### Discovery and creation

Startup restores the last saved folder. Changing it clears the selection
and leaves all files in place. Regaining focus while idle refreshes the
list. A missing or replaced root requires a new choice. Each row is a
distinct immediate child directory with a regular `CMakeLists.txt` and
either a valid `olivia.project` or a matching record in the user's settings.
The marker contains the two bytes `1` and LF. The launcher skips symbolic
links, Windows reparse points, staging folders and directories containing
`CMakeCache.txt` or `CMakeFiles`. Listing and selection run no game code
or build commands. Selection shows the full path.

**Create** takes one directory name. It rejects empty names, navigation
components, separators, reserved device names and existing destinations.
The launcher stages the marker and six files from the
[minimal game](../examples/minimal_game) in a sibling directory.
These are `CMakeLists.txt`, `game.cmake`, `game.c`, `game.h`, `test_game.c`
and `wasm.mjs`. Publication renames the complete directory without
replacement. Failure cleanup targets only the launcher's temporary files.

Use local UTF-8 paths without links, semicolons, double quotes, angle
brackets, unbalanced square brackets, vertical bars or line breaks.
Windows uses drive-letter paths
and wide filesystem calls. Project paths must fit below 260 UTF-16
code units on Windows or 4096 UTF-8 bytes on Linux, including 32 units
of headroom for generated paths. The cache directory reserves 17 units
for a separator and build key plus 96 units for generated files. CMake,
project inputs and individual toolchains can impose tighter limits.
Linux requires a filesystem that reports birth times through `statx` and
supports `renameat2` with `RENAME_NOREPLACE` for creation.

### Trust, settings and builds

Each user has a `root` file containing the chosen absolute path and one
file per known project, keyed by filesystem identity and containing its
absolute path. These files contain UTF-8 without a trailing newline.
Identity includes volume or device, file index or inode and creation
time. A project becomes known after creation or when its editor reports
`Opened Edit`. A marker alone grants no trust. Opening an unfamiliar
source folder requires confirmation before any build script or native
code runs. Trust applies to the directory and path, including later
edits to its contents. Opening an external game changes neither the
chosen root nor the game's source layout.

| Platform | Settings and locks | Build cache |
| --- | --- | --- |
| Windows | `%LOCALAPPDATA%\Olivia\Launcher` | `build` under settings |
| Linux | `$XDG_CONFIG_HOME/olivia`, default `~/.config/olivia` | `$XDG_CACHE_HOME/olivia`, default `~/.cache/olivia` |

The launcher holds an exclusive per-project lock from configuration
through editor exit. Other launcher instances using those settings cannot
build or trash that project during the session. Closing a busy launcher
hides it until the job ends. The build key includes project identity,
source path, Olivia checkout, generator, compiler and configuration.
The launcher checks the `olivia-source` and `olivia-profile` records
before reusing the directory. A mismatch stops the build.
Each open configures the source in its own cache directory with
`OLIVIA_ROOT` pointing to the launcher's checkout, `OLIVIA_BUILD_EDITOR=ON`
and `BUILD_TESTING=OFF`. The launcher inherits the compiler environment,
builds both `olivia_editor` and `olivia_module`, reads the executable path
from `editor-<configuration>.txt` and passes the absolute build root as
its only argument. Failures stop the sequence and display the stage and
recent diagnostics. **Retry** restarts configuration.

### Trash

**Delete project…** requires a known, selected direct child and a
supported trash service. The launcher checks the root and child identities
before confirmation and again before the move. The confirmation shows
the name and full path and covers all contents. **Cancel** is the default.
Windows limits recycling to supported fixed volumes, requests
[`FOFX_RECYCLEONDELETE`](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ifileoperation-setoperationflags)
and [vetoes a transfer](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ifileoperationprogresssink-predeleteitem)
without the recycle flag or with a different directory identity.
Linux uses `g_file_trash`. The launcher never retries a failed move
as a permanent delete. A successful move clears the selection. The
launcher refreshes after a move attempt and retains the separate build
cache. See the [walkthrough](README.md#manage-games-in-olivia-launcher)
for recovery.

## Editor

The [editor](../src/editor/main.c) opens the existing module listed in
`olivia-<configuration>.txt` under the supplied build directory. Build
before launching. Missing or invalid initial modules fail startup.
In the **Edit** Viewport, press inside the triangle to select it, or
elsewhere in that view to clear selection. Dragging retains the grab
offset and clamps travel. Release
or focus loss ends dragging. An **F5** press starts fresh state at the
edited position or stops Play and restores it. Repeating a held key does
not toggle again. Both modes reuse the same window and Vulkan resources.
The mesh viewer ignores picks on the mesh and shows the initial camera pose in **Edit**.
**F5** enables the camera in **Play** and restores its initial pose on exit.

### Editor workspace

In **Edit**, the [workspace](../src/editor/workspace.c) starts with the
**Outliner** on the left, **Viewport** in the center and **Content Browser**
below. Projects with a configured scene also have an **Inspector** on
the right. Other projects list the game primitive in the **Outliner**.

- Click **x** on a title or the corresponding toolbar button to close
  a panel. Each toolbar button toggles its panel independently. The
  toolbar remains available with all panels closed. **Reset** restores
  the initial positions, sizes and visibility without changing the scene.
- Drag a title onto another panel to exchange slots. Drag toward a
  vacant edge or center to move into the empty slot. A highlighted
  rectangle shows a valid destination. A release without a target
  preserves the layout. Drag a divider to resize neighboring panels.
  Losing focus or resizing the window cancels a pending drag.
- Open panels share the available space. If their minimum sizes cannot
  fit, the editor hides their controls and asks for more room. Resizing
  or closing panels restores the controls when they fit.
- The game receives the Viewport body dimensions when visible.
  [Vulkan](../src/graphics/vulkan.c) restricts the game draw to this
  rectangle. Closing the Viewport suppresses game drawing in **Edit**.
  Only a press in the Viewport body can start a game drag. Coordinates
  are relative to its top left. The drag retains capture until release
  or cancellation. Click a title to focus its panel. Each keyboard
  action reaches at most one panel.
- **Play F5** runs the game across the entire window. Returning to
  **Edit** restores the session's panel positions, dimensions and
  visibility. Reopening the editor starts with the default layout.

### Content Browser

**F3** toggles the [Content Browser](../src/editor/browser.c) in **Edit**
on Windows and Linux. Each open reads `content-<configuration>.txt`
from the supplied build directory. The [build](../cmake/Olivia.cmake)
records the project source directory, the optional project scene and the
registered mesh names with their GLB inputs and configuration-specific
outputs. Listing an output does not build it.

The [catalog](../src/editor/catalog.c) merges these paths with files
under the project source directory. It skips dot-prefixed entries,
symbolic links, Windows reparse points and directories named `build`,
`CMakeFiles` or `node_modules` or containing `CMakeCache.txt`.
The list groups meshes (`.omesh`), scenes (`.oscene`), Blender files
(`.blend`) and exports (`.glb`) in that order. Each path appears once.
A missing or unreadable catalog shows an error. A successful scan with
no assets shows an empty list.

The browser shows up to eight assets per page, in two columns when
at least 472 pixels wide. Hover or use **Tab** with browser focus to
inspect a path. Click or press **Enter** to open a row in Blender or
change pages. Labels can abbreviate paths and use the editor's bitmap
font. Selection retains the full path. Returning from **Play** or
reopening the browser starts it on page one.

### Opening assets in Blender

Each row activation starts one [Blender process](../src/editor/blender.c)
with automatic script execution disabled and an explicit Olivia script.
The editor passes paths as individual arguments and continues running.
Closing the editor leaves Blender open. The environment variable
`OLIVIA_BLENDER` overrides the executable path cached by CMake under the
same name. By default CMake searches for `blender` on the path and in
standard installation locations, including Blender Foundation under
Program Files on Windows. Blender is optional at build time.

| Row | Editing target |
| --- | --- |
| `.blend` | Open the file with the [Olivia exporter](../tools/blender.py). |
| `.glb` | Import the file into an empty session with the exporter available. |
| `.omesh` | Resolve the registered GLB input or, for an unregistered mesh, a sibling GLB with the same stem. Open the corresponding `.blend` if available. Otherwise import the GLB. |
| `.oscene` | Validate the scene and resolve its asset ID to a registered GLB or, when unregistered, `<asset>.glb` beside the scene. Open the saved hierarchy in a new session. Unsaved inspector edits block opening that scene. |

Missing sources, invalid scenes and launch failures produce a diagnostic.
The browser reports unsuccessful Blender exits while open. No activation
writes to the compiled mesh or changes the running game's selection.

The [scene tool](../tools/blender_scene.py) maps groups to empties and
the mesh leaf to the imported mesh. Olivia coordinates (X, Y, Z) map to
Blender (X, −Z, Y). **Olivia > Save Scene** in **Object Mode** writes the
original project file. IDs and record order survive renaming and
reparenting. The [scene limits](#scene-format) apply on import and save.
Keep the original set of objects, with translation and uniform scale.
Rotation, parent inverses, constraints and animation are unsupported.
Loading another file or saving the session as a `.blend` disables the
scene writer. Reopen the editor to see external placement changes.

### Hierarchy and inspector

For projects with `SCENE`, the editor reads the project file once at
startup. In **Edit**, **F2** toggles the [Inspector](../src/editor/panel.c).
The mesh is the initial selection. Click an indented **Outliner** row
to select by ID. **Inspector** shows the name, parent,
local coordinates, scale and world position. Each **−** or **+** press
changes one local value by 0.05. **Parent** lists groups that preserve
a valid hierarchy and transforms. The root has no parent control.
Invalid edits leave the tree and placement unchanged. Accepted edits
update the tree, inspector and view in the same frame.

The inspector uses compact controls when its body is narrower than
308 pixels or shorter than 240 pixels. Selection and edits survive
panel closure, rearrangement, mode changes, module replacement and
live asset updates.

**Unsaved** indicates a difference from the loaded or last saved scene.
The [inspector](../src/scene_file.c) and Blender each claim an exclusive
`.tmp` sibling before comparing the project file with the last bytes
that writer loaded or saved. A mismatch or deletion prevents replacement.
The inspector shows **File changed** and retains its pending edits.
On other failures it shows **Save failed** and a second press retries.
Each writer closes the complete temporary file before atomic replacement.
Saving a clean inspector preserves the timestamp. There is no autosave
or merge. Closing the editor discards pending changes.

### Code replacement

The [worker](../src/editor/reload.c) polls modification times roughly
every 30 ms between jobs for up to 256 listed game sources and headers,
including the explicit `MESH` source when present. It watches the selected
GLB separately for `LIVE_ASSET` projects. It ignores the scene, compiled assets,
generated C and Blender files. Use paths
under 4096 bytes representable by the host file APIs. Keep CMake and
the compiler environment available. Give the editor exclusive build
access. Reconfigure and reopen after changing the file list or engine.
A code save triggers `cmake --build . --target olivia_module --config <configuration>`
in that directory. The worker loads a distinct, closed copy of the
resulting DLL or shared object and hands off the latest candidate.
A build, load or validation failure reports diagnostics and leaves the
active session intact. Save again to retry.

Before replacing a module, the editor checks the scene kind. For
embedded meshes it compares counts and array bytes while both modules are loaded.
For PBR this includes normal and UV data, draw ranges, factors,
texture descriptors and every mip byte. Addresses may change.
A change to the scene kind or embedded contents requires reopening the project.
Rejection leaves the active game, state and GPU buffers intact.
Between frames in **Play**, a compatible replacement preserves all bytes,
including the clock fraction and pending input. Only after the old calls return
can the worker unload the previous image. A change to layout ID, size
or alignment during Play queues a valid replacement until Edit. The
title requests a restart. Stop with **F5**, then press **F5** again for
a fresh session. A newer accepted candidate supersedes a queued one.

### Live asset replacement

The [viewer](../examples/mesh_viewer/CMakeLists.txt) selects one live
asset. For these projects the build manifest lists the module path,
`asset olivia_asset_<name>`, absolute source and binary paths, frame
float count and watched code paths on separate lines. If configured,
the line `scene` and the absolute project scene path follow the float
count and precede the watched code paths. The editor reads
the configured `.omesh` at startup. A missing, invalid or mismatched
binary fails startup. Build the project before opening it.

In Blender, [Export to Olivia](../tools/blender.py) exports one mesh
in Object Mode beside a saved `.blend`. A mesh without material slots
uses the position-only profile. With materials, the operator checks the
[supported Principled BSDF connections](../examples/mesh_viewer/README.md#export-the-pbr-scene)
before invoking the glTF exporter. An unsupported connection reports the
material. Only a successful temporary export replaces the same-stem GLB.
The compiler checks the exported format and limits separately.

**3D Viewport > Sidebar > Olivia > Auto Export on Save** starts off.
Enabling it binds the current saved `.blend` path for this session.
It works independently of the preview engine and build selection.
**Ctrl+S** and **File > Save** to that same path prepare the GLB after
a successful source save, including from mesh **Edit Mode**. Blender
temporarily switches to **Object Mode** for glTF export, then restores
the editing mode. The manual operator still requires **Object Mode**.

The destination in the save event must match both the bound path and
the active file. Saving a copy elsewhere or failing to save leaves
the opt-in intact without triggering an export. Blender 5.3.1 also
reports a copy written over the active path as a save to that path.
It triggers the same export as **Ctrl+S**. Changing the active
path, loading a file or unregistering clears the opt-in. The **Olivia
Export** panel shows the target and reports the last result. An export
failure preserves the saved source and prior GLB. Save again to retry.

During an active preview refresh, only the most recent eligible save
can publish after refresh. The temporary GLB contains that save's
edits. Later unsaved changes stay in Blender. Disabling automatic export,
switching files, unregistering or exiting cancels pending publication.
A successful export marks an existing preview stale until **Refresh**.
If a refresh fails while an export waits, the preview panel retains
the refresh error and the export panel reports the publication result.

In **Edit** and **Play**, a new GLB modification time triggers
`cmake --build . --target olivia_asset_<name> --config <configuration>`.
Use a fresh timestamp when copying an older file. The same worker
serializes code and asset builds, reads and validates the binary, and
discards results superseded during preparation. The next scan picks
up the newer edit. A prepared asset can replace the active one while
a code layout change waits for **Edit**.

Between frames, the editor compares the new contents with the active
data. Identical data logs `Unchanged asset` and skips upload. For new
contents, Vulkan waits for both frame fences, prepares a separate set
of buffers, draw ranges, textures and descriptors, and retires the
previous set only after successful upload. It reuses the device, pipeline
and swapchain. The first successful presentation logs `Asset Play` or
`Asset Edit`, matrix entries, timing and source path. Replacement keeps
the session, storage, clock and input intact. A build, read, layout
or recoverable upload failure reports a diagnostic and keeps the current
asset. Export again to retry, even when the binary already exists.
Device loss can still end the session.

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
geometry arrays and optional normal and UV data in one buffer. Each
fenced frame slot owns a depth image and view recreated with the swapchain.
For PBR, upload RGBA8 sRGB and UNORM images once per asset via a coherent staging
buffer. Complete the copies and transition to shader reads before the
first draw. Bind the maps per range and push 80 camera bytes plus
32 material bytes. Only the camera values change during an orbit.

## Browser

The [web page](../src/platform/web.html.in) starts loading WebAssembly and
initializing WebGPU concurrently. A compatible WebGPU adapter and a secure
context such as HTTPS or localhost are required. The page displays startup
errors and device loss. Reload to restart after a failure.

Each animation frame calls the [Wasm export](../src/platform/web.c)
`frame(elapsed_s, held, pressed, width, height)`. Both masks use left,
right, up and down bits 1, 2, 4 and 8 respectively. Width and height are
canvas pixels. The result is a stable byte offset in the exported memory
for four, sixteen or twenty 32-bit floats. The page reuses a single typed view and uniform
buffer, and resets the time reference on visibility changes.
With `SCENE`, the first frame decodes the embedded bytes. On rejection
it returns zero and the page displays the static diagnostic at the
offset returned by `scene_error()`.
Mesh builds also export `positions()` and `indices()` as stable byte offsets
and `vertex_count()` and `index_count()` as element counts. The page checks
alignment and memory bounds before creating typed views. It uploads the
arrays to separate four-byte-aligned buffers and replaces a canvas-sized
`depth24plus` texture on resize. A zero extent skips drawing.

For PBR, `normal_uv()` returns the attribute offset. `draw_count()`
and `texture_count()` give the lengths for `draw_range(i)` and
`texture_info(i)`. Each returns zero outside the array or a stable
offset to the corresponding version 2 record. Each texture record adds
a uint32 pixel offset. The page rejects mismatched scene exports before
reading the frame. The [WebGPU bindings](../src/platform/pbr.js) upload
the validated views once. Group 0 binds the camera, material, base map,
data map and shared sampler at bindings 0 through 4 respectively.

## Build and tests

The [CMake project](../CMakeLists.txt) requests `c_std_23`, disables C
extensions and builds only the selected platform. Slang compiles the
[triangle](../src/graphics/triangle.slang), [mesh](../src/graphics/mesh.slang),
[PBR](../src/graphics/pbr.slang) and [UI](../src/graphics/ui.slang)
shaders to embedded SPIR-V with Vulkan push constants on desktop. Web
builds inline the selected scene shader and optional UI shader as WGSL
with WebGPU uniform bindings.
Editing the HTML template leaves shader compilation and
Wasm linking untouched.

| Setting | Effect |
| --- | --- |
| Desktop, `BUILD_TESTING=ON` (default) | CTest runs `olivia_game` without a window. The [triangle test](../examples/minimal_game/test_game.c) covers timing, movement, taps and bounds. The [viewer test](../examples/mesh_viewer/test_game.c) covers projection, orbit, elevation stops, taps and resizing. |
| Web, `BUILD_TESTING=ON` | CTest runs `olivia_wasm` in Node.js for [triangle movement](../examples/minimal_game/wasm.mjs) or [camera and geometry](../examples/mesh_viewer/wasm.mjs), including reuse of Wasm memory. |
| `MESH_ASSET`, `BUILD_TESTING=ON` | Adds [`olivia_mesh_compiler`](../tests/mesh.mjs) for conversion, malformed input and publication. Desktop also runs [`olivia_mesh_file`](../tests/mesh_file.c) for validation and comparison with embedded arrays. Web tests receive the binary path after the Wasm path for the same comparison. |
| `UI` or editor with `SCENE`, desktop tests | Adds [`olivia_ui`](../tests/ui.c) for validation, clipping, routing and cached output. A game with `UI` also adds [`olivia_ui_screen`](../tests/ui_check.c) and its `olivia_ui_check` executable. |
| Viewer, `VIEWER_UI=ON` (default off) | Includes [hud.c](../examples/mesh_viewer/hud.c) in linked games and the watched module. Web tests check camera reset and draw generations. |
| `BUILD_TESTING=OFF` | No test registration or test-only dependencies. |
| `SCENE`, `BUILD_TESTING=ON` | Desktop adds [`olivia_scene`](../tests/scene.c) for decoding, composition, editing and save failures. Editor builds also add [`olivia_panel`](../tests/panel.c) for controls, resizing, invalid edits and retry. Web tests receive the project scene path after the mesh path to check placement and the PBR eye. |
| Desktop viewer, `VIEWER_SCENE=ON` | Adds the explicit `olivia_preview` target outside the default build. It works with the editor and tests disabled. The [foreground Blender test](../tests/preview.ps1) runs separately from CTest. |
| Desktop, `OLIVIA_BUILD_EDITOR=ON` (default off) | Adds `olivia_module`, `olivia_editor` and, when testing, [`olivia_session`](../tests/editor.c) for editing and module and asset swaps, [`olivia_catalog`](../tests/catalog.c) for project discovery and [`olivia_browser`](../tests/browser.c) for browser controls. |
| Desktop editor, Blender integration | [`olivia_blender`](../tests/blender.c) uses a stand-in executable under CTest. The [Windows interaction test](../tests/content_window.ps1) and [background Blender tests](../tests/blender_scene.py) run separately. |
| Desktop editor, `BUILD_TESTING=ON` | [`olivia_dock`](../tests/dock.c) checks the [docking model](../src/editor/dock.h) without a window. Open panels fill the work area with disjoint frames and dividers. A drop exchanges slots. Cancel restores the previous sizes. Insufficient space yields no partial frames and preserves the layout for the next resize. |
| Desktop editor workspace | [`olivia_workspace`](../tests/workspace.c) runs the editor screen under CTest with a sample catalog. It checks panel controls, local coordinates, focus, layout changes, mode transitions and reuse of unchanged output. |
| Repository desktop build, `OLIVIA_BUILD_LAUNCHER=ON` (default off) | Adds [`olivia_launcher` and the private screen library](../cmake/Launcher.cmake). Testing adds [`olivia_launcher`](../tests/launcher.c) and [`olivia_launcher_screen`](../tests/launcher_screen.c) with isolated settings and substitutes for dialogs, trash and subprocesses. Single-configuration builds require `CMAKE_BUILD_TYPE`. |
| Desktop, `OLIVIA_BENCHMARK=ON` (default off) | [Replay](../benchmarks/benchmark.c) scripted movement, warm up for 60 frames, measure 300 frames, print timings and exit. Skipped frames and early termination fail the run. The editor also records up to one million frame timestamps and prints them on exit. |

CTest does not exercise window creation, browser events or GPU drawing.
Use the [interactive checks](README.md), [Windows reload test](../tests/reload.ps1)
and [benchmark procedure](benchmarks/README.md)
for those paths.
