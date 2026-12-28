# Prepare the mesh viewer assets

Use [marker.blend](marker.blend) as the art source. The
[viewer build](../../docs/README.md#orbit-a-blender-mesh) runs Node.js
on [marker.glb](marker.glb) and places `desktop-marker.omesh` beside
the game. You can distribute just these two files on a machine with
the required Vulkan driver. To inspect materials, use the
[PBR build](../../docs/README.md#compare-pbr-in-the-game-editor-and-browser)
and [reference source](reference.blend) instead.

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

1. Open the saved file in Blender 5.3.1. Keep one mesh object with
   applied transforms and one meter per Blender unit.
2. To overwrite [marker.glb](marker.glb) beside the source, run this
   command in Blender's **Python Console**. It uses the bundled glTF
   exporter, binary output and **+Y Up**.

   ```python
   bpy.ops.export_scene.gltf(filepath=bpy.path.abspath("//marker.glb"), export_format="GLB", export_yup=True, export_materials="NONE", export_normals=False, export_texcoords=False, export_tangents=False, export_animations=False, export_skins=False, export_morph=False, export_draco_mesh_compression_enable=False, export_meshopt_compression_enable=False)
   ```

3. From the Olivia repository root, reuse the configured desktop tree
   from the viewer build. Run the first command to prepare assets alone.
   The second also builds the game if needed. Restart to see the change.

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
Close each program after the initial scene appears. The editor changes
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
./olivia_editor.exe "$PWD"
Move-Item 0.ppm editor.ppm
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

## Export the PBR scene

1. Open [reference.blend](reference.blend) in Blender 5.3.1. Keep one
   mesh with applied transforms, smooth sphere normals, one UV set
   and four opaque, backface-culled Principled BSDF materials. The
   ceramic and both copper finishes use constants. **Chart** uses
   **Swatches** as sRGB base color and **MetallicRoughness** as
   non-color data, green to roughness and blue to metallic.
2. To try a texture change, work on a copy. Paint the upper-left
   tile green and pack the image. Check the graph before export.
   Bake unsupported static effects into the maps. A GLB cannot report
   Blender nodes that the exporter omitted.
3. In Blender's **Python Console**, export the source beside the saved file.

   ```python
   bpy.ops.export_scene.gltf(filepath=bpy.path.abspath("//reference.glb"), export_format="GLB", export_yup=True, export_materials="EXPORT", export_normals=True, export_texcoords=True, export_tangents=False, export_animations=False, export_skins=False, export_morph=False, export_draco_mesh_compression_enable=False, export_meshopt_compression_enable=False)
   ```

4. From the repository root, run
   `cmake --build build/007/editor --target olivia --verbose` for
   the configured source. After a texture-only change expect one
   `desktop-reference.omesh` update. Restart the game and inspect the
   edited tile. Rebuild `olivia_module` and reopen the editor for the
   same change. Rebuild the web tree before serving it again.

To generate the original artwork in a new directory with Blender on
your path, run the following from the repository root. The
[script](reference.py) defines the exact chart samples and dimensions.
Sphere triangle order can vary when regenerating the Blender source.
Use the checked-in export for pixel comparisons. See the
[supported subset](../../docs/specification.md#textured-mesh-format).

```sh
blender --background --factory-startup --python examples/mesh_viewer/reference.py -- build/007/art
```
