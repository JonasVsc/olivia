"""Run in foreground Blender through save.ps1, on a disposable viewer copy."""

import csv
from pathlib import Path
import runpy
from struct import unpack_from
import sys
import traceback
from time import perf_counter
from unittest.mock import patch

import bmesh
import bpy


def wait_for_asset():
    deadline = perf_counter() + 15
    while perf_counter() < deadline:
        line = log.readline()
        if line.startswith("Asset "):
            if pose not in line:
                raise AssertionError(f"Lost pose {pose} in {line}")
            return float(line.split("end_s=")[1].split()[0])
        if line:
            raise RuntimeError(line)
        yield 0.05
    raise TimeoutError(f"No editor update: {plugin['auto_export'].message}")


def shortcut():
    # Blender's event queue handles the shortcut, even with another app in front.
    for value in ("PRESS", "RELEASE"):
        bpy.context.window.event_simulate(type="S", ctrl=True, value=value, x=300, y=350)
    yield from wait_for_asset()
    yield 0.2
    if bpy.data.is_dirty:
        raise AssertionError("Ctrl+S left the source dirty")


def tab():
    mesh = bmesh.from_edit_mesh(bpy.context.active_object.data)
    return [round(v.co.x, 3) for v in mesh.verts if v.select]


def measure(edit, change, expected, writer):
    wm = bpy.context.window_manager
    # Repacking identical pixels can change PNG compression in the GLB.
    # Compare compiled data with the original, then use this export for
    # the byte checks between saves of the same packed texture.
    if binary.read_bytes() != baseline:
        raise AssertionError("The warm-up did not restore the original mesh")
    initial = glb.read_bytes()
    replace = Path.replace
    published = []

    def publish(temporary, target):
        result = replace(temporary, target)
        published.append(perf_counter())
        return result

    for i in range(1, 6):
        for enabled in ((False, True) if i % 2 else (True, False)):
            wm.olivia_auto_export = enabled
            change(True)
            published.clear()
            with patch.object(Path, "replace", publish):
                start = perf_counter()
                status = bpy.ops.wm.save_mainfile()
                elapsed = perf_counter() - start
            if "FINISHED" not in status or len(published) != int(enabled):
                raise AssertionError(f"Unexpected save: {plugin['auto_export'].message}")
            row = [edit, i, int(enabled), round(elapsed * 1000, 3)]
            if enabled:
                end = yield from wait_for_asset()
                row += [round((published[0] - start) * 1000, 3), round((end - published[0]) * 1000, 3)]
                if row[-1] <= 0 or glb.read_bytes() != expected:
                    raise AssertionError("Wrong export or mismatched clocks")
                data = binary.read_bytes()
                draws = 28 + 32 * 6433
                if edit == "short":
                    if any(abs(unpack_from("<f", data, 20 + 12*i)[0] - 0.10) > 1e-6 for i in (19, 20, 30, 31)):
                        raise AssertionError("Wrong marker tab")
                elif edit == "rough":
                    if unpack_from("<f", data, draws + 2*40 + 36)[0] != 0.75:
                        raise AssertionError("Wrong roughness")
                elif unpack_from("3B", data, draws + 4*40 + 2*20) != (0, 255, 0):
                    raise AssertionError("Wrong tile")
            elif glb.read_bytes() != initial:
                raise AssertionError("Disabled save changed the GLB")
            else:
                row += ["", ""]
            writer.writerow(row)
            change(False)
            bpy.ops.wm.save_mainfile()
            if enabled:
                yield from wait_for_asset()
            if glb.read_bytes() != initial or binary.read_bytes() != baseline:
                raise AssertionError("Baseline export was not restored")
            yield 0.1


def run():
    plugin["register"]()
    wm = bpy.context.window_manager
    wm.olivia_auto_export = True
    if blend.stem == "marker":
        obj = bpy.data.objects["Marker"]
        bpy.context.view_layer.objects.active = obj
        obj.select_set(True)
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="DESELECT")
        for vertex in bmesh.from_edit_mesh(obj.data).verts:
            vertex.select = abs(vertex.co.x - 0.18) < 1e-6
        bmesh.update_edit_mesh(obj.data)
        bpy.ops.ed.undo_push(message="Original tab")

        def change(short):
            bpy.ops.transform.translate(value=(-0.08 if short else 0.08, 0, 0))

        edit = "short"
    else:
        tree = bpy.data.materials["Polished copper"].node_tree
        roughness = tree.nodes["Principled BSDF"].inputs["Roughness"]

        def change(rough):
            roughness.default_value = 0.75 if rough else 0.25

        edit = "rough"
    change(True)
    bpy.ops.ed.undo_push(message="Saved edit")
    yield from shortcut()
    expected = glb.read_bytes()
    if expected == initial:
        raise AssertionError("Missing shortcut edit")
    if edit == "short":
        if bpy.context.mode != "EDIT_MESH" or tab() != [0.10] * 4:
            raise AssertionError("Lost selection")
        bpy.ops.ed.undo()
        if bpy.context.mode != "EDIT_MESH" or tab() != [0.18] * 4:
            raise AssertionError("Undo failed")
    else:
        change(False)
    yield from shortcut()
    if glb.read_bytes() != initial:
        raise AssertionError("Ctrl+S failed to restore original GLB")
    with (tree_dir / "save.csv").open("w", newline="") as output:
        writer = csv.writer(output)
        writer.writerow(["edit", "round", "enabled", "save_ms", "publication_ms", "reload_ms"])
        yield from measure(edit, change, expected, writer)
        if edit == "rough":
            image = bpy.data.images["Swatches.png"]
            original = list(image.pixels)
            green = original.copy()
            for y in range(64, 128):
                green[4*y*512:4*y*512+256] = [0, 1, 0, 1] * 64

            def paint(enabled):
                image.pixels.foreach_set(green if enabled else original)
                image.update()
                image.pack()

            paint(True)
            yield from shortcut()
            expected = glb.read_bytes()
            paint(False)
            yield from shortcut()
            yield from measure("green", paint, expected, writer)


def tick():
    try:
        return next(steps)
    except StopIteration:
        print("OLIVIA_SAVE_TIMING passed", flush=True)
    except Exception:
        traceback.print_exc()
    plugin["unregister"]()
    log.close()
    bpy.ops.wm.quit_blender()


root = Path(__file__).resolve().parents[1]
tree_dir, pose = sys.argv[sys.argv.index("--") + 1:]
tree_dir = Path(tree_dir)
blend = Path(bpy.data.filepath).resolve()
if bpy.app.background or not blend.is_relative_to((root / "build").resolve()):
    raise RuntimeError("Use foreground Blender on a scratch copy under build/")
glb = blend.with_suffix(".glb")
initial = glb.read_bytes()
binary = tree_dir / f"desktop-{blend.stem}.omesh"
baseline = binary.read_bytes()
log = (tree_dir / "editor.log").open(encoding="utf-8")
log.seek(0, 2)
plugin = runpy.run_path(str(root / "tools/blender.py"))
bpy.context.preferences.view.show_splash = False
steps = run()
bpy.app.timers.register(tick, first_interval=0.5)
