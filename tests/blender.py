"""Run in background Blender on a viewer copy. See examples/mesh_viewer/README.md."""

from pathlib import Path
import runpy
import sys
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


def run(edit, path):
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
