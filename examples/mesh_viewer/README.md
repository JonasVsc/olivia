# Prepare the mesh viewer marker

Use [marker.blend](marker.blend) as the art source. The
[viewer build](../../docs/README.md#orbit-a-blender-mesh) runs Node.js
on [marker.glb](marker.glb) and places `desktop-marker.omesh` beside
the game. You can distribute just these two files on a machine with
the required Vulkan driver.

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

The [compiler](../../tools/mesh.mjs) accepts this export layout only. Use one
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
