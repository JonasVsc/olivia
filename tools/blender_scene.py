"""Open a GLB or edit its placement in an Olivia scene in a fresh Blender."""

from ctypes import c_float
from pathlib import Path
import re
import runpy
from struct import Struct
import sys
from typing import NamedTuple

import bpy
from mathutils import Matrix


HEADER = Struct("<4sIII32s")
RECORD = Struct("<II16s4f")
MAX_NODES = 8


class Node(NamedTuple):
    id: int
    parent: int
    name: str
    position: tuple
    scale: float


def check_transform(position, scale, label):
    if not (c_float(0.01).value <= scale <= 100 and all(-1000 <= x <= 1000 for x in position)):
        raise ValueError(f"Invalid {label} transform")


def validate(nodes, mesh):
    ids = {node.id for node in nodes}
    if 0 in ids or len(ids) != len(nodes) or mesh not in ids:
        raise ValueError("Invalid node or mesh ID")
    if len({node.name.lower() for node in nodes}) != len(nodes):
        raise ValueError("Duplicate node name")
    if sum(node.parent == 0 for node in nodes) != 1:
        raise ValueError("Expected one root")
    for node in nodes:
        if node.parent == mesh or (node.parent and node.parent not in ids):
            raise ValueError("Expected a group as parent")
        if node.name.strip() != node.name or not re.fullmatch(r"[A-Za-z0-9_' -]{1,15}", node.name):
            raise ValueError(f"Invalid node name '{node.name}'")
        check_transform(node.position, node.scale, f"local {node.name}")

    # Compose in binary32 as in scene.c, independent of record order.
    world = {0: ((0, 0, 0), 1)}
    while len(world) <= len(nodes):
        before = len(world)
        for node in nodes:
            if node.id in world or node.parent not in world:
                continue
            origin, factor = world[node.parent]
            position = tuple(c_float(p + c_float(factor * x).value).value
                             for p, x in zip(origin, node.position))
            scale = c_float(factor * node.scale).value
            check_transform(position, scale, f"world {node.name}")
            world[node.id] = position, scale
        if len(world) == before:
            raise ValueError("Cycle in scene hierarchy")


def read_scene(path):
    with path.open("rb") as file:
        return file.read(HEADER.size + MAX_NODES * RECORD.size + 1)


def decode(data, asset):
    if len(data) < HEADER.size:
        raise ValueError("Incomplete scene header")
    magic, version, count, mesh, name = HEADER.unpack_from(data)
    if magic != b"OSCN" or version != 1 or not 2 <= count <= MAX_NODES:
        raise ValueError("Invalid scene header")
    if len(data) != HEADER.size + count * RECORD.size:
        raise ValueError("Invalid scene length")
    if not re.fullmatch(r"[a-z][a-z0-9_]{0,30}", asset) or name.rstrip(b"\0") != asset.encode():
        raise ValueError("Invalid or mismatched scene asset")
    nodes = [Node(key, parent, label.rstrip(b"\0").decode("ascii"), (x, y, z), scale)
             for key, parent, label, x, y, z, scale in RECORD.iter_unpack(data[HEADER.size:])]
    validate(nodes, mesh)
    return mesh, nodes


def replace_scene(path, previous, data):
    # Share the inspector's exclusive sibling. Only its owner can clean it up.
    temporary = path.with_suffix(path.suffix + ".tmp")
    file = temporary.open("xb")
    try:
        with file:
            if read_scene(path) != previous:
                raise ValueError("Scene changed on disk. Reopen it before saving.")
            file.write(data)
        temporary.replace(path)
    except Exception:
        temporary.unlink(missing_ok=True)
        raise


class Scene:
    def __init__(self, path, asset):
        self.path = path
        self.previous = read_scene(path)
        self.mesh, self.nodes = decode(self.previous, asset)

    def attach(self, context):
        scene = context.scene
        if len(scene.objects) != 1 or scene.objects[0].type != "MESH":
            raise ValueError("Expected one mesh in the scene GLB")
        mesh = scene.objects[0]
        if not mesh.matrix_basis.is_identity:
            raise ValueError("Apply transforms before exporting the scene GLB")
        mesh.name = next(node.name for node in self.nodes if node.id == self.mesh)
        objects = {}
        for node in self.nodes:
            obj = mesh
            if node.id != self.mesh:
                obj = bpy.data.objects.new(node.name, None)
                obj.empty_display_size = 0.15
                scene.collection.objects.link(obj)
            objects[node.id] = obj
        for node in self.nodes:
            obj = objects[node.id]
            obj.parent = objects.get(node.parent)
            x, y, z = node.position
            obj.location = x, -z, y
            obj.scale = (node.scale,) * 3
            obj.rotation_mode = "XYZ"
            obj.lock_rotation = (True,) * 3
        context.view_layer.update()
        self.scene_uid = scene.session_uid
        # Keep file order and IDs outside the .blend, stable across renames and undo.
        self.ids = {obj.session_uid: key for key, obj in objects.items()}

    def save(self, scene):
        objects = {obj.session_uid: obj for obj in scene.objects}
        if objects.keys() != self.ids.keys():
            raise ValueError("Restore the original scene objects")
        nodes = []
        for uid, key in self.ids.items():
            obj = objects[uid]
            if obj.type != ("MESH" if key == self.mesh else "EMPTY"):
                raise ValueError(f"Restore the object type of {obj.name}")
            parent = 0
            if obj.parent:
                if obj.parent.session_uid not in self.ids or obj.parent_type != "OBJECT":
                    raise ValueError("Expected a scene group as parent")
                if not obj.matrix_parent_inverse.is_identity:
                    raise ValueError(f"Clear Parent Inverse on {obj.name} before saving")
                parent = self.ids[obj.parent.session_uid]
            x, y, z = obj.location
            scale, sy, sz = obj.scale
            if not scale == sy == sz:
                raise ValueError(f"Use uniform scale on {obj.name}")
            basis = Matrix.Diagonal((scale, scale, scale, 1))
            basis.translation = obj.location
            if obj.matrix_basis != basis or obj.constraints or obj.animation_data:
                raise ValueError("Remove rotation, delta transforms, constraints and animation "
                                 f"on {obj.name}")
            nodes.append(Node(key, parent, obj.name, (x, z, -y), scale))
        validate(nodes, self.mesh)
        data = self.previous[:HEADER.size] + b"".join(
            RECORD.pack(n.id, n.parent, n.name.encode("ascii"), *n.position, n.scale)
            for n in nodes)
        replace_scene(self.path, self.previous, data)
        self.previous = data


active = None


def forget_scene(*args):
    global active
    active = None


class OLIVIA_OT_save_scene(bpy.types.Operator):
    bl_idname = "olivia.save_scene"
    bl_label = "Save Scene"
    bl_description = "Save the hierarchy, names, local positions and uniform scales to the .oscene"

    @classmethod
    def poll(cls, context):
        return (active is not None and not bpy.data.filepath and context.scene is not None
                and context.scene.session_uid == active.scene_uid and context.mode == "OBJECT")

    def execute(self, context):
        try:
            active.save(context.scene)
        except (OSError, ValueError) as error:
            self.report({"ERROR"}, str(error))
            return {"CANCELLED"}
        self.report({"INFO"}, f"Saved {active.path}")
        return {"FINISHED"}


class OLIVIA_PT_scene(bpy.types.Panel):
    bl_label = "Olivia Scene"
    bl_space_type = "VIEW_3D"
    bl_region_type = "UI"
    bl_category = "Olivia"

    @classmethod
    def poll(cls, context):
        return OLIVIA_OT_save_scene.poll(context)

    def draw(self, context):
        layout = self.layout
        layout.label(text=active.path.name, translate=False)
        if context.object:
            layout.prop(context.object, "parent")
            layout.label(text="G to move, S for uniform scale")
        layout.operator("olivia.save_scene", icon="FILE_TICK")


def main(args):
    global active
    if len(args) not in (1, 3) or bpy.data.filepath:
        raise ValueError("Use a fresh Blender session with -- <GLB> [<scene> <asset>]")
    glb = Path(args[0])
    if not glb.is_absolute() or glb.suffix.lower() != ".glb":
        raise ValueError("Expected an absolute .glb path")
    scene = None
    if len(args) == 3:
        path = Path(args[1])
        if not path.is_absolute() or path.suffix.lower() != ".oscene":
            raise ValueError("Expected an absolute .oscene path")
        scene = Scene(path, args[2])

    bpy.ops.wm.read_homefile(use_factory_startup=True, use_empty=True)
    if "FINISHED" not in bpy.ops.import_scene.gltf(filepath=str(glb)):
        raise ValueError(f"Cannot import {glb}")
    if scene is None:
        runpy.run_path(str(Path(__file__).with_name("blender.py")))["register"]()
        return
    scene.attach(bpy.context)
    if not hasattr(bpy.types, "OLIVIA_OT_save_scene"):
        bpy.utils.register_class(OLIVIA_OT_save_scene)
        bpy.utils.register_class(OLIVIA_PT_scene)
    active = scene
    bpy.app.handlers.load_pre.append(forget_scene)


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1:])
