# Prepare the mesh viewer marker

Use [marker.blend](marker.blend) as the source. Builds reuse [mesh.c](mesh.c)
without running Blender or Node.js. To verify the checked-in data, run
this command from the game directory with Node.js.

```sh
node prepare.mjs --check
```

Expect `38 vertices, 204 indices`. The check compares the generated C
with the file on disk and exercises malformed inputs in memory. It
writes nothing.

## Export the source

1. Open the saved file in Blender 5.3.1. Keep one mesh object with
   applied transforms and one meter per Blender unit.
2. To overwrite [marker.glb](marker.glb) beside the source, run this
   command in Blender's **Python Console**. It uses the bundled glTF
   exporter, binary output and **+Y Up**.

   ```python
   bpy.ops.export_scene.gltf(filepath=bpy.path.abspath("//marker.glb"), export_format="GLB", export_yup=True, export_materials="NONE", export_normals=False, export_texcoords=False, export_tangents=False, export_animations=False, export_skins=False, export_morph=False, export_draco_mesh_compression_enable=False, export_meshopt_compression_enable=False)
   ```

3. Run the following commands in the game directory. Rebuild and reopen
   the viewer after a geometry change.

   ```sh
   node prepare.mjs
   node prepare.mjs --check
   ```

[prepare.mjs](prepare.mjs) accepts this export layout only. Use one
scene, one node without transform fields and one indexed triangle
primitive. The embedded buffer contains packed float32 positions followed
by uint16 indices, each with a separate view and no stride or accessor
offset. Limits are 3 MiB per GLB, 65,535 vertices and 1,048,576 indices.
Validation errors leave the existing C file intact.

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
