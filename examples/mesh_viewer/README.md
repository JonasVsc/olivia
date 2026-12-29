# Prepare the mesh viewer assets

Use [marker.blend](marker.blend) as the art source. The
[viewer build](../../docs/README.md#orbit-a-blender-mesh) runs Node.js
on [marker.glb](marker.glb) and places `desktop-marker.omesh` beside
the game. With the default settings, distribute these two files on a machine with
the required Vulkan driver. To inspect materials, use the
[PBR build](../../docs/README.md#compare-pbr-in-the-game-editor-and-browser)
and [reference source](reference.blend) instead.
To see either saved scene in Blender, follow the
[viewport walkthrough](../../docs/README.md#preview-olivia-in-blender).

## Edit the camera controls

Enable `VIEWER_UI` to show the camera angle and **Reset view** in **Play**,
the desktop game and the browser. Edit the screen in [hud.c](hud.c).
The viewer exposes azimuth and elevation in hundredths of a degree.
Follow the [screen editing walkthrough](../../docs/README.md#edit-a-game-screen-in-c23)
to move the button, expose elevation and check the result by ID.
Keep the default off for the reference captures below.

## Package an edited scene

Follow [Edit and save a scene](../../docs/README.md#edit-and-save-a-scene)
to change the placement in a viewer copy. With `-DVIEWER_SCENE=ON`,
the desktop game also needs [marker.oscene](marker.oscene) or
[reference.oscene](reference.oscene) beside its executable. Build
`olivia` after saving to update that copy. Reopen the editor to load
external changes to the project file.

For the browser, use the same project directory and the
[Wasm tools](../../docs/README.md#build-and-run-on-the-web). From the
Olivia root in Developer PowerShell, run the following commands.

```powershell
cmake -S build/009/viewer -B build/009/web -G Ninja "-DOLIVIA_ROOT=$PWD" --toolchain "$PWD/cmake/wasm32.cmake" -DCMAKE_BUILD_TYPE=Release -DVIEWER_SCENE=ON
cmake --build build/009/web
ctest --test-dir build/009/web --output-on-failure --no-tests=error
node tools/serve.mjs build/009/web
```

Expect `olivia_mesh_compiler` and `olivia_wasm` to pass. Check the smaller,
right-shifted plaque at [localhost](http://127.0.0.1:8153/) and stop the
server with **Ctrl+C**. Rebuild and reload after saving. The two web files
remain `index.html` and `olivia.wasm`.

For PBR, add `-DVIEWER_PBR=ON` to both configure commands in fresh build
directories. Select **Reference** in place of **Marker**. Keep the original
scene for the [reference comparison](#compare-reference-images). To
restore the initial view, close the editor, copy the original
`reference.oscene` back into your viewer copy, update its modification
time and rebuild both targets. Placement edits leave the Blender files
and exports unchanged.

## Export to a running editor

Work on a [copy of the viewer](../../docs/README.md#open-an-independent-game-in-the-editor).
Export replaces the `.glb` beside the saved `.blend` with the same stem.
Use the copy you configured for the editor. The [viewer](CMakeLists.txt)
selects `marker.glb` by default or `reference.glb` with `-DVIEWER_PBR=ON`.

1. Start Olivia Editor. Press **F5**, orbit a little with **Right** and
   release the key while the arrow or the chart is still visible.
2. Open the corresponding `.blend` in Blender 5.3.1. In the **Scripting**
   workspace, use the **Text Editor** to open [tools/blender.py](../../tools/blender.py)
   from the Olivia checkout. Choose **Run Script** once per Blender session.
3. In the **3D Viewport**, press **N** to open the sidebar and select
   **Olivia**. Check that the destination matches the GLB watched by the
   editor. Enable **Auto Export on Save**. Each save replaces that file
   even if the editor is closed. You can use any Blender render engine.
4. Edit the [marker](#export-the-source) or the [materials](#export-the-pbr-scene).
   Save or pack modified PNGs first. Press **Ctrl+S** in **Object Mode**
   or mesh **Edit Mode**. Check the **Olivia Export** panel for the result.
   You can also export without saving the source through **File > Export >
   Export to Olivia** in **Object Mode**.
5. Look for `Asset Play` in the editor terminal. The new shape or finish
   should appear at the same camera angle. Orbit again, then press **F5**
   to return to the front view with the new asset. Save again without
   editing and look for `Unchanged asset`. In **Edit**, a changed export
   produces `Asset Edit`.

Automatic export starts off. Enable it again after opening a file or
using **Save As** to change paths. **Save Copy** to another path leaves
the original choice and both exports alone. Overwriting the active
`.blend` with **Save Copy** triggers export just like a normal save.
If a Blender preview is refreshing,
Olivia holds the latest saved export until it finishes. Turning off
the option cancels that pending export. Click **Refresh** again to
update Blender's preview.

The command uses Blender's binary glTF exporter with **+Y Up**. It
exports positions alone for a mesh without material slots and includes
normals, UVs and materials for a mesh with slots. It replaces the GLB
only after the temporary export succeeds. If Blender reports a material
error, fix the named graph. If the editor reports a preparation error,
check the [asset limits](../../docs/specification.md#compiled-mesh-assets).
The source can save successfully even if the export fails. Fix the
reported cause and press **Ctrl+S** again to retry. Leave the build
directory to the editor while it runs.

## Compare two standalone builds

From the Olivia repository root, with the desktop build tools, Clang,
Ninja and Node.js on your path, run the [incremental check](../../tests/assets.mjs).
It works in a fresh directory under `build/` and leaves the example untouched.

```sh
node tests/assets.mjs
```

The test registers two copies of `marker.glb` under different names.
It checks the commands, file hashes and timestamps after shortening
one tab, removing an output, changing the tool and repairing a truncated
input. The truncation deliberately triggers one failed build. Expect a
zero exit and two final lines with `original` and `short` paths and hashes.
Launch `olivia.exe` (Linux `olivia`) in each directory. The shorter tab
ends 0.10 m to the right of center, down from 0.18 m. At 960 × 540,
pixel (518, 325) changes from orange to blue. The plaque keeps its width.

## Export the source

Keep one mesh object without material slots, with applied transforms
and one meter per Blender unit. To shorten the tab from 0.18 to 0.10 m,
run these lines in Blender's **Python Console** on the original shape,
pressing **Enter** twice after the loop.

```python
mesh = bpy.data.objects["Marker"].data
for i in (19, 20, 30, 31): mesh.vertices[i].co.x = 0.10

mesh.update()
```

[Export to Olivia](#export-to-a-running-editor). For standalone builds,
close the editor and reuse the configured tree from the viewer build.
From the repository root, run the first command to prepare assets alone.
The second also builds the game if needed. Restart the game to see the change.

```sh
cmake --build build/006/editor --target olivia_assets --verbose
cmake --build build/006/editor --target olivia --verbose
```

For the marker, the [compiler](../../tools/mesh.mjs) accepts this layout. Use one
scene, one node without transform fields and one indexed triangle
primitive. The embedded buffer contains packed float32 positions followed
by uint16 indices, each with a separate view and no stride or accessor
offset. Limits are 3 MiB per GLB, 65,535 vertices and 1,048,576 indices.
Validation errors leave the existing binary intact. After copying in
an older export, update its modification time so the build detects it.
See the [binary format and target rules](../../docs/specification.md#compiled-mesh-assets).

## Check scale and orientation

The exporter maps Blender `(x, y, z)` to `(x, z, −y)` once. For example,
the front tip at `(0, −0.25, 0.28)` becomes `(0, 0.28, 0.25)` in meters.
The two solids occupy these ranges in the exported mesh.

| Solid | X (m) | Y (m) | Z (m) | Triangles |
| --- | --- | --- | --- | --- |
| Plaque | −0.50 to 0.50 | −0.44 to 0.44 | −0.30 to −0.25 | 28 |
| Arrow | −0.22 to 0.22 | −0.28 to 0.28 | 0.20 to 0.25 | 40 |

At 960 × 540, expect a blue plaque about 234 pixels wide behind the
orange arrow. The tip points up and the tab extends right. Orbit halfway
around with **Right** for two seconds. The plaque now covers the arrow.

## Compare reference images

Use the two PBR builds above. Open a fresh Developer PowerShell in the
repository root with the Vulkan SDK screenshot and validation layers.
Close each program after the screenshot layer saves the frame. In the
editor, press **F5** immediately to enter **Play** before frame 300.
Leave the camera still so the game fills the capture. The editor changes
to the project build directory, so save the game capture before
starting the editor. Use a new build directory if you need to keep
previous captures.

```powershell
$env:VK_INSTANCE_LAYERS = "VK_LAYER_KHRONOS_validation;VK_LAYER_LUNARG_screenshot"
$env:VK_LAYER_VALIDATE_SYNC = "1"
$env:VK_SCREENSHOT_FORMAT = "UNORM"
$env:VK_SCREENSHOT_FRAMES = "0"
Push-Location build/007/editor
./olivia.exe
Move-Item 0.ppm game.ppm
$env:VK_SCREENSHOT_FRAMES = "300"
./olivia_editor.exe "$PWD"
Move-Item 300.ppm editor.ppm
Pop-Location
$edge = "C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe"
node tests/capture.mjs build/007/web "$edge"
node tests/reference.mjs build/007/editor/game.ppm build/007/editor/editor.ppm build/007/web/front.ppm
```

Check both screenshot logs for a successful save. Close this shell
before timing. The [browser test](../../tests/capture.mjs) takes a path
to a WebGPU-capable Chromium browser. It serves the build on loopback,
uses a fresh profile under the web build and reads the canvas after
drawing. It saves `front.png`, `front.ppm` and a 45° `orbit.ppm`.
Resizing to portrait, suspending at zero size, restoring and reversing
the orbit must recover the initial view.

The [comparison](../../tests/reference.mjs) checks both metal highlight
widths and the ceramic color. It predicts all 16 tile centers from the
known texels, camera rays and light. Expect `chartMax` at most 3 per
8-bit channel. Against the game, at least 99% of the union of non-background
pixels must agree within 3 in every RGB channel.
The [reference image](../../docs/reference.png) shows the tested framing.

## Check the Blender viewport

Use a fresh copy from the [preview walkthrough](../../docs/README.md#preview-olivia-in-blender)
with the original placement and GLB. Close the game and editor.
The following test changes the copied copper material export and
temporarily damages and repairs a compiled mesh. Keep other builds
and the editor out of this directory until it finishes.

1. Save the initial `game.ppm` and `editor.ppm` as in
   [Compare reference images](#compare-reference-images), substituting
   `build/010/editor` for `build/007/editor`. Skip the browser commands.
   Close that shell so Blender does not inherit the screenshot layer.
2. Run these commands from the Olivia root in Developer PowerShell 7.
   The [launcher](../../tests/preview.ps1) uses a fresh Blender profile
   and temporary directory. Leave the window unobstructed. The
   [test](../../tests/preview.py) needs a 3D Viewport at least 960 × 540
   physical pixels across. Pass `-Blender` with the full executable
   path if Blender 5.3.1 is installed elsewhere.

   ```powershell
   ./tests/preview.ps1 -Build build/010/editor -Output build/010/view -Checks -Copper
   node tests/reference.mjs build/010/editor/game.ppm build/010/editor/editor.ppm build/010/view.ppm
   ```

3. Check for `OLIVIA_RESIZE passed`, `OLIVIA_RETRY passed` and
   `OLIVIA_CAPTURE passed`. The rejected node, project, mesh and
   short frame are intentional. The test saves the full window to
   `view.png` and its native-size crop to `view.ppm`. Look for clear
   RGB (5, 7, 14), a red tile above the gray row and the same probe
   and foreground tolerances as the browser. The second capture,
   `view-copper.png`, shows the broader reflection.
4. Reopen and recapture the game and editor with the updated mesh.
   Use `copper-game.ppm` and `copper-editor.ppm` for the new names.
   From the root, run the following comparison. Expect two broad
   reflections, with the center span near 95 pixels instead of 48.

   ```powershell
   node tests/reference.mjs --copper build/010/editor/copper-game.ppm build/010/editor/copper-editor.ppm build/010/view-copper.ppm
   ```

For the marker, use another copy without `-DVIEWER_PBR=ON`. Select
`marker.blend` for manual preview. Omit `-Copper` in the test command
and pass `--marker` before the three paths in the comparison. After
[saving the placement](../../docs/README.md#edit-and-save-a-scene),
recapture all three images and use `--placed`. Check the upright arrow,
right tab and the change from 234 to 125 pixels in plaque width.

If **Olivia Preview** marks a frame stale, check the system console
for the file and cause. Verify the project, configuration and compiler
environment. Correct the source, export again if needed and click
**Refresh**. If only the prepared mesh is damaged, rebuild it from
the GLB with a fresh export. Nothing in this procedure requires changing
your Blender preferences.

## Export the PBR scene

1. Open [reference.blend](reference.blend) in Blender 5.3.1. Keep one
   mesh with applied transforms, smooth sphere normals, one UV set
   and four opaque, backface-culled Principled BSDF materials. The
   ceramic and both copper finishes use constants. **Chart** uses
   **Swatches** as sRGB base color and **MetallicRoughness** as
   non-color data, green to roughness and blue to metallic.
2. In the **Shader Editor**, set **Polished copper** roughness from
   0.25 to 0.75. [Export to Olivia](#export-to-a-running-editor).
   Check that the middle reflection broadens.
3. Paint the upper-left tile of **Swatches.png** green and pack the
   image. Export again. In the front view at 960 × 540, pixel (171, 369)
   should change from red to green.
4. For a standalone update, close the editor. From the repository root, run
   `cmake --build build/007/editor --target olivia --verbose` for
   the configured source. Restart the game and inspect the edited tile.
   Rebuild the web tree before serving it again.

Connect the Principled BSDF directly to a single **Material Output** for
all renderers. Leave other inputs at their defaults. For **Base Color**,
use a constant or a direct **Image Texture**. For **Roughness** and
**Metallic**, use constants or the green and blue channels of one
**Separate Color** node in RGB mode fed by an **Image Texture**.
Save or pack PNGs and use the default UV coordinates, flat projection,
linear interpolation and repeat wrapping. Bake unsupported static
effects into these maps before exporting.

To generate the original artwork in a new directory with Blender on
your path, run the following from the repository root. The
[script](reference.py) defines the exact chart samples and dimensions.
Sphere triangle order can vary when regenerating the Blender source.
Use the checked-in export for pixel comparisons. See the
[supported subset](../../docs/specification.md#textured-mesh-format).

```sh
blender --background --factory-startup --python examples/mesh_viewer/reference.py -- build/007/art
```

## Test the export in background Blender

From the Olivia repository root in PowerShell with Blender on your path,
use a fresh copy. The [test](../../tests/blender.py) edits in memory and
exports through the same operator. Each command starts from the saved
source. You can run the individual commands while playing that copy in
the editor.

```powershell
New-Item -ItemType Directory -Force build/008 | Out-Null
Copy-Item examples/mesh_viewer build/008/viewer -Recurse
blender --background --factory-startup build/008/viewer/marker.blend --python-exit-code 1 --python tests/blender.py -- short
blender --background --factory-startup build/008/viewer/marker.blend --python-exit-code 1 --python tests/blender.py -- original
foreach ($edit in 'rough', 'green', 'reject', 'original') {
    blender --background --factory-startup build/008/viewer/reference.blend --python-exit-code 1 --python tests/blender.py -- $edit
}
```

Expect `OLIVIA_EXPORT` for each run. The green edit includes the roughness
change. The rejection test deliberately fails publication and connects a
**Noise Texture** to **Polished copper**. It verifies that the previous
GLB keeps its bytes and modification time. The final exports restore the
originals for the [reference comparison](#compare-reference-images).

Run the save checks on the same restored copies. Each command saves a
temporary copy and exercises successful saves, failure, retry, **Save
Copy**, **Save As** and file changes. Expect `OLIVIA_SAVE marker passed`
and `OLIVIA_SAVE reference passed`. The write errors are intentional.

```powershell
foreach ($name in 'marker', 'reference') {
    blender --background --factory-startup --disable-autoexec "build/008/viewer/$name.blend" --python-exit-code 1 --python tests/blender.py -- save
}
```

To test overlapping saves, follow the [viewport check](#check-the-blender-viewport)
on a fresh PBR copy. Add `-SaveChecks` to the launcher command. This
also saves the copied `reference.blend`. Expect `OLIVIA_PENDING_SAVE passed`.
For the **Ctrl+S** shortcut and editor checks, run the
[save benchmark](../../docs/benchmarks/2026-12-28-save.md).
