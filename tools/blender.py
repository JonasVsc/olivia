"""Run in Blender's Text Editor to register File > Export > Export to Olivia."""

from pathlib import Path
from tempfile import NamedTemporaryFile

import bpy


def source(socket, kind, output):
    if socket.is_linked:
        link = socket.links[0]
        node = link.from_node
        if (node.type == kind and link.from_socket.name == output
                and not node.mute and not link.is_muted and link.is_valid):
            return node
        raise ValueError(f"Unsupported {node.name} connection to {socket.name}")
    raise ValueError(f"Expected {kind} on {socket.name}")


def image_map(socket, color_space):
    node = source(socket, "TEX_IMAGE", "Color")
    image = node.image
    for socket in node.inputs:
        if socket.is_linked:
            raise ValueError(f"Unsupported {socket.links[0].from_node.name} on {node.name}")
    if node.projection != "FLAT" or node.interpolation != "Linear" or node.extension != "REPEAT":
        raise ValueError(f"Use default UVs, flat projection, linear repeat on {node.name}")
    if (not image or not image.size[0] or image.colorspace_settings.name != color_space
            or image.file_format != "PNG" or image.is_dirty):
        raise ValueError(f"Save or pack a {color_space} PNG for {node.name}")


def check_material(material):
    # Inspect the connected graph before glTF can silently drop unsupported nodes.
    tree = material.node_tree
    outputs = [n for n in tree.nodes if n.type == "OUTPUT_MATERIAL"] if tree else []
    if len(outputs) != 1 or outputs[0].target != "ALL":
        raise ValueError("Use one Material Output for all renderers")
    output = outputs[0]
    for socket in output.inputs:
        if socket.name != "Surface" and socket.is_linked:
            raise ValueError(f"Unsupported connection to {socket.name}")
    inputs = source(output.inputs["Surface"], "BSDF_PRINCIPLED", "BSDF").inputs
    if not material.use_backface_culling or inputs["Alpha"].default_value != 1:
        raise ValueError("Use an opaque material with backface culling")
    for socket in inputs:
        if socket.is_linked and socket.name not in ("Base Color", "Roughness", "Metallic"):
            raise ValueError(f"Unsupported {socket.links[0].from_node.name} on {socket.name}")
    if inputs["Base Color"].is_linked:
        image_map(inputs["Base Color"], "sRGB")
    if inputs["Roughness"].is_linked or inputs["Metallic"].is_linked:
        split = source(inputs["Roughness"], "SEPARATE_COLOR", "Green")
        if split.mode != "RGB" or source(inputs["Metallic"], "SEPARATE_COLOR", "Blue") != split:
            raise ValueError("Use green and blue from one RGB Separate Color node")
        image_map(split.inputs["Color"], "Non-Color")


def export(context):
    blend = Path(bpy.data.filepath)
    if blend.suffix.lower() != ".blend":
        raise ValueError("Save the .blend before exporting")
    objects = context.scene.objects
    if context.mode != "OBJECT" or len(objects) != 1 or objects[0].type != "MESH":
        raise ValueError("Export one mesh in Object Mode")
    mesh = objects[0]
    pbr = bool(mesh.material_slots)
    for slot in mesh.material_slots:
        if not slot.material:
            raise ValueError("Remove empty material slots")
        try:
            check_material(slot.material)
        except ValueError as error:
            raise ValueError(f"Material {slot.material.name}: {error}") from error

    path = blend.with_suffix(".glb")
    with NamedTemporaryFile(dir=path.parent, suffix=".glb", delete=False) as file:
        temporary = Path(file.name)
    try:
        result = bpy.ops.export_scene.gltf(
            filepath=str(temporary), check_existing=False, export_format="GLB",
            use_active_scene=True, export_yup=True,
            export_materials="EXPORT" if pbr else "NONE",
            export_normals=pbr, export_texcoords=pbr, export_tangents=False,
            export_animations=False, export_skins=False, export_morph=False,
            export_draco_mesh_compression_enable=False, export_meshopt_compression_enable=False,
        )
        if "FINISHED" not in result or not temporary.stat().st_size:
            raise ValueError(f"glTF export failed for {path}")
        temporary.replace(path)
    finally:
        temporary.unlink(missing_ok=True)
    return path


class EXPORT_SCENE_OT_olivia(bpy.types.Operator):
    bl_idname = "export_scene.olivia"
    bl_label = "Export to Olivia"
    bl_description = "Replace the GLB beside the saved Blender file for Olivia"

    def execute(self, context):
        try:
            path = export(context)
        except (ValueError, OSError, RuntimeError) as error:
            self.report({"ERROR"}, str(error))
            return {"CANCELLED"}
        self.report({"INFO"}, f"Exported {path}")
        return {"FINISHED"}


def menu(self, context):
    self.layout.operator(EXPORT_SCENE_OT_olivia.bl_idname)


def register():
    bpy.utils.register_class(EXPORT_SCENE_OT_olivia)
    bpy.types.TOPBAR_MT_file_export.append(menu)


def unregister():
    bpy.types.TOPBAR_MT_file_export.remove(menu)
    bpy.utils.unregister_class(EXPORT_SCENE_OT_olivia)


if __name__ == "__main__" and not hasattr(bpy.types, "EXPORT_SCENE_OT_olivia"):
    register()
