"""Generate the reference art with Blender in an empty output directory.

blender --background --factory-startup --python reference.py -- OUTPUT_DIRECTORY
"""

from math import pi
from pathlib import Path
from struct import pack
import sys
import zlib

import bpy
from mathutils import Quaternion


def chart_image(name, color):
    # Define the exact RGB8 samples, including a high-frequency strip for
    # checking minification. PNG and the exported UVs both start at top left.
    swatches = bytes.fromhex(
        "FF4848 FF9024 FFD839 6AE06C 30DDD2 3F92FF 876BFF EE5DB1 "
        "FFFFFF DDDDDD B0B0B0 808080 4D4D4D 202020 481E5D 1BA7EC"
    )
    rows = bytearray()
    for y in range(128):
        rows.append(0)
        for x in range(512):
            if not color:
                rows.extend((255, 160, 32) if y < 64 else (255, 96, 128))
            elif y >= 112:
                rows.extend((255 * ((x + y) % 2),) * 3)
            else:
                i = (8 * (y // 64) + x // 64) * 3
                rows.extend(swatches[i:i + 3])

    def chunk(tag, data):
        return pack(">I", len(data)) + tag + data + pack(">I", zlib.crc32(tag + data))

    path = output / (name + ".png")
    path.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", pack(">IIBBBBB", 512, 128, 8, 2, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(rows))
        + chunk(b"IEND", b"")
    )
    image = bpy.data.images.load(str(path))
    image.colorspace_settings.name = "sRGB" if color else "Non-Color"
    image.pack()
    image.filepath = "//" + path.name
    path.unlink()
    return image


def material(name, rgb, metallic, roughness):
    mat = bpy.data.materials.new(name)
    shader = mat.node_tree.nodes["Principled BSDF"]
    shader.inputs["Base Color"].default_value = (*rgb, 1)
    shader.inputs["Metallic"].default_value = metallic
    shader.inputs["Roughness"].default_value = roughness
    # Keep the opaque, single-sided glTF material at its default settings.
    mat.use_backface_culling = True
    return mat


def chart():
    mat = material("Chart", (1, 1, 1), 1, 1)
    tree = mat.node_tree
    inputs = tree.nodes["Principled BSDF"].inputs
    base = tree.nodes.new("ShaderNodeTexImage")
    base.location = (-650, 400)
    base.image = chart_image("Swatches", True)
    tree.links.new(base.outputs["Color"], inputs["Base Color"])
    mr = tree.nodes.new("ShaderNodeTexImage")
    mr.location = (-650, 50)
    mr.image = chart_image("MetallicRoughness", False)
    split = tree.nodes.new("ShaderNodeSeparateColor")
    split.location = (-330, 50)
    tree.links.new(mr.outputs["Color"], split.inputs["Color"])
    tree.links.new(split.outputs["Green"], inputs["Roughness"])
    tree.links.new(split.outputs["Blue"], inputs["Metallic"])
    return mat


output = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
output.mkdir(parents=True, exist_ok=True)
if any(output.iterdir()):
    raise ValueError("Choose an empty directory")
if not bpy.app.background:
    raise RuntimeError("Use a background Blender process with --factory-startup")
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.file_preview_type = "NONE"
scene = bpy.context.scene
scene.unit_settings.system = "METRIC"
scene.unit_settings.length_unit = "METERS"

# In Blender, -Y faces the camera and +Z points up.
copper = (0.955, 0.638, 0.538)
for x, mat in [
    (-0.96, material("Ceramic", (0.045, 0.45, 0.46), 0, 0.4)),
    (0, material("Polished copper", copper, 1, 0.25)),
    (0.96, material("Rough copper", copper, 1, 0.75)),
]:
    bpy.ops.mesh.primitive_uv_sphere_add(segments=64, ring_count=32, radius=0.4,
                                         location=(x, 0, 0.27))
    sphere = bpy.context.object
    sphere.data.materials.append(mat)
    for face in sphere.data.polygons:
        face.use_smooth = True

mesh = bpy.data.meshes.new("Reference")
mesh.from_pydata([(-1.32, 0, -0.70), (1.32, 0, -0.70),
                  (1.32, 0, -0.26), (-1.32, 0, -0.26)], [], [(0, 1, 2, 3)])
uv = mesh.uv_layers.new(name="UVMap")
for i, point in enumerate([(0, 0), (1, 0), (1, 1), (0, 1)]):
    uv.uv[i].vector = point
mesh.materials.append(chart())
obj = bpy.data.objects.new("Reference", mesh)
scene.collection.objects.link(obj)
bpy.context.view_layer.objects.active = obj
bpy.ops.object.select_all(action="SELECT")
bpy.ops.object.join()
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type == "VIEW_3D":
            view = area.spaces.active.region_3d
            view.view_distance = 3
            view.view_rotation = Quaternion((1, 0, 0), pi / 2)
            area.spaces.active.overlay.show_overlays = False
            area.spaces.active.shading.color_type = "TEXTURE"

bpy.ops.wm.save_as_mainfile(filepath=str(output / "reference.blend"), compress=True)
bpy.ops.export_scene.gltf(
    filepath=str(output / "reference.glb"), export_format="GLB", export_yup=True,
    export_materials="EXPORT", export_normals=True, export_texcoords=True,
    export_tangents=False, export_animations=False, export_skins=False, export_morph=False,
    export_draco_mesh_compression_enable=False, export_meshopt_compression_enable=False,
)
