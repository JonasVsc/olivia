"""Run in background Blender on a viewer copy. See examples/mesh_viewer/README.md."""

from pathlib import Path
import runpy
from shutil import copyfile
import sys
from tempfile import TemporaryDirectory
from time import perf_counter
from unittest.mock import patch

import bpy


def edit_scene(edit):
    if edit == "original":
        return
    if edit == "short":
        mesh = bpy.data.objects["Marker"].data
        ends = [v for v in mesh.vertices if abs(v.co.x - 0.18) < 1e-6]
        if len(ends) != 4:
            raise ValueError("Expected four vertices on the original tab")
        for vertex in ends:
            vertex.co.x = 0.10
        mesh.update()
        return
    if edit not in ("rough", "green", "reject"):
        raise ValueError("Choose original, short, rough, green or reject")
    tree = bpy.data.materials["Polished copper"].node_tree
    inputs = tree.nodes["Principled BSDF"].inputs
    if edit == "reject":
        noise = tree.nodes.new("ShaderNodeTexNoise")
        tree.links.new(noise.outputs["Color"], inputs["Base Color"])
        return
    inputs["Roughness"].default_value = 0.75
    if edit == "green":
        # Blender numbers the rows from the bottom. Pack the painted pixels
        # just as an artist would before exporting from the Image Editor.
        image = bpy.data.images["Swatches.png"]
        pixels = list(image.pixels)
        for y in range(64, 128):
            start = 4 * y * 512
            pixels[start:start + 256] = [0, 1, 0, 1] * 64
        image.pixels.foreach_set(pixels)
        image.update()
        image.pack()


def expect_error(path, reason):
    previous = path.read_bytes(), path.stat().st_mtime_ns
    try:
        bpy.ops.export_scene.olivia()
    except RuntimeError as error:
        if reason not in str(error):
            raise
    else:
        raise AssertionError(f"Expected {reason}")
    if previous != (path.read_bytes(), path.stat().st_mtime_ns):
        raise AssertionError("Failed export changed the existing GLB")


def check_saves(path):
    wm = bpy.context.window_manager
    auto = script["auto_export"]
    original = path.read_bytes()
    replace = Path.replace
    publications = []

    def record(temporary, target):
        if target != path or temporary.parent != path.parent or temporary == path:
            raise AssertionError(f"Unexpected replacement of {target}")
        publications.append(target)
        return replace(temporary, target)

    def save(expected):
        count = len(publications)
        if "FINISHED" not in bpy.ops.wm.save_mainfile() or len(publications) != count + expected:
            raise AssertionError(f"Expected {expected} publications: {auto.message}")

    if wm.olivia_auto_export:
        raise AssertionError("Enabled on file load")
    with patch.object(Path, "replace", record):
        edit_scene("short" if path.stem == "marker" else "rough")
        stamp = path.stat().st_mtime_ns
        save(0)
        wm.olivia_auto_export = True
        if publications or path.read_bytes() != original or path.stat().st_mtime_ns != stamp:
            raise AssertionError("Enabling or saving while disabled published an asset")
        save(1)
        edited = path.read_bytes()
        if edited == original or auto.failed:
            raise AssertionError("Missing saved change")
        save(1)
        bpy.ops.export_scene.olivia()
        if len(publications) != 3 or path.read_bytes() != edited:
            raise AssertionError("Manual and automatic exports differ")
        before = path.stat().st_mtime_ns
        with patch.object(Path, "replace", side_effect=OSError("test replacement failure")):
            save(0)
        if not auto.failed or "test replacement failure" not in auto.message:
            raise AssertionError("Missing replacement error")
        if path.stem == "reference":
            edit_scene("reject")
            save(0)
            if not auto.failed or "Polished copper: Unsupported Noise Texture" not in auto.message:
                raise AssertionError("Missing material error")
            nodes = bpy.data.materials["Polished copper"].node_tree.nodes
            nodes.remove(nodes["Noise Texture"])
        if (path.read_bytes() != edited or path.stat().st_mtime_ns != before
                or list(path.parent.glob("*.glb")) != [path]):
            raise AssertionError("Rejected save damaged or leaked a GLB")
        save(1)
        if auto.failed or path.read_bytes() != edited:
            raise AssertionError("Retry failed")
        other = path.with_name("other.blend")
        bpy.ops.wm.save_as_mainfile(filepath=str(other), copy=True)
        script["saved"]()
        if not wm.olivia_auto_export or len(publications) != 4:
            raise AssertionError("Save Copy or unknown destination changed the opt-in or GLB")
        try:
            bpy.ops.wm.save_as_mainfile(filepath=str(other / "bad.blend"))
        except RuntimeError:
            pass
        if not wm.olivia_auto_export or not auto.failed or len(publications) != 4:
            raise AssertionError("Failed source save changed the opt-in or GLB")
        save(1)
        wm.olivia_auto_export = False
        save(0)
        bpy.ops.export_scene.olivia()
        wm.olivia_auto_export = True
        bpy.ops.wm.save_as_mainfile(filepath=str(other))
        if wm.olivia_auto_export or len(publications) != 6 or other.with_suffix(".glb").exists():
            raise AssertionError("Save As carried over export state")
    wm.olivia_auto_export = True
    bpy.ops.wm.open_mainfile(filepath=str(path.with_suffix(".blend")))
    if bpy.context.window_manager.olivia_auto_export:
        raise AssertionError("File load carried over export state")
    print(f"OLIVIA_SAVE {path.stem} passed")


def run(edit, path):
    if edit == "save":
        # Never save over the input, even when the caller already uses a copy.
        with TemporaryDirectory(prefix="Olivia save ") as folder:
            source = Path(folder) / blend.name
            copyfile(blend, source)
            copyfile(path, source.with_suffix(".glb"))
            bpy.ops.wm.open_mainfile(filepath=str(source))
            check_saves(source.with_suffix(".glb"))
        return
    # Observe the exact publication boundary without timing the operator's
    # report or Blender's startup, file load and shutdown.
    replace = Path.replace
    published = None

    def publish(temporary, target):
        nonlocal published
        if target != path or temporary.parent != path.parent or temporary == path:
            raise AssertionError(f"Unexpected export from {temporary} to {target}")
        if edit == "reject":
            raise OSError("Simulated publication failure")
        replace(temporary, target)
        published = perf_counter()

    if edit == "reject":
        before = set(path.parent.glob("*.glb"))
        with patch.object(Path, "replace", publish):
            expect_error(path, "Simulated publication failure")
        if before != set(path.parent.glob("*.glb")):
            raise AssertionError("Leaked a temporary export")
        edit_scene(edit)
        expect_error(path, "Material Polished copper: Unsupported Noise Texture")
        print("OLIVIA_EXPORT rejected=publication,node")
        return

    edit_scene(edit)
    with patch.object(Path, "replace", publish):
        start = perf_counter()
        result = bpy.ops.export_scene.olivia()
    if "FINISHED" not in result or published is None:
        raise AssertionError(f"Missing publication of {path}")
    print(f"OLIVIA_EXPORT edit={edit} export_ms={(published-start)*1000:.3f} "
          f"published_s={published:.7f}")


root = Path(__file__).resolve().parents[1]
blend = Path(bpy.data.filepath).resolve()
if not bpy.app.background or not bpy.data.filepath or blend.parent == root / "examples/mesh_viewer":
    raise RuntimeError("Use background Blender on a copy of the viewer's .blend")
script = runpy.run_path(str(root / "tools/blender.py"))
script["register"]()
try:
    run(sys.argv[sys.argv.index("--") + 1], blend.with_suffix(".glb"))
finally:
    script["unregister"]()
