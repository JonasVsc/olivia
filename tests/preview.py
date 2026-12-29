"""Capture Olivia in Blender's actual viewport. Launch with tests/preview.ps1."""

from io import BytesIO
import json
from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory
import traceback
from time import perf_counter
from unittest.mock import patch

import bpy
import numpy as np


def refresh(failure=None):
    generation = preview.generation + 1
    if "FINISHED" not in bpy.ops.olivia.refresh() or bpy.ops.olivia.refresh.poll():
        raise AssertionError("Refresh did not start exclusively")
    while preview.process:
        yield 0.05
    if failure:
        if failure not in preview.error or preview.generation != generation - 1:
            raise AssertionError(f"Expected rejection for {failure}, got {preview.error}")
        return
    if preview.error:
        raise RuntimeError(preview.error)
    deadline = perf_counter() + 5
    while preview.drawn != generation:
        if perf_counter() > deadline:
            raise TimeoutError(f"Missing viewport draw {generation}")
        yield 0.05
    # The draw callback runs before Blender composites the window.
    yield 0.2


def capture(region, prefix):
    x, y, w, h = preview.rect
    if (w, h) != (960, 540) or (x, y) != ((region.width-w)//2, (region.height-h)//2):
        raise AssertionError(f"Expected a centered native frame, got {preview.rect}")
    x += region.x
    y += region.y
    png = prefix + ".png"
    if "FINISHED" not in bpy.ops.screen.screenshot(filepath=png, check_existing=False):
        raise RuntimeError("Window screenshot failed")
    image = bpy.data.images.load(png)
    try:
        # Read raw PNG channels. Blender's window and pixel rows both start at bottom left.
        image.colorspace_settings.name = "Non-Color"
        width, height = image.size
        pixels = np.empty((height, width, 4), dtype=np.float32)
        image.pixels.foreach_get(pixels.ravel())
        crop = pixels[y:y+h, x:x+w, :3][::-1]
        rgb = np.rint(crop * 255).astype(np.uint8)
    finally:
        bpy.data.images.remove(image)
    Path(prefix + ".ppm").write_bytes(b"P6\n960 540\n255\n" + rgb.tobytes())
    print(f"OLIVIA_WINDOW {width}x{height} crop=({x},{y},{w},{h}) {png}", flush=True)
    if (rgb.shape != (540, 960, 3) or list(rgb[0, 0]) != [5, 7, 14]
            or not np.any(rgb != rgb[0, 0])):
        raise AssertionError(f"Bad crop or clear color {rgb[0, 0]}")
    return np.count_nonzero(rgb[164, 355:605, 0] > 150)


def reject(operator, reason):
    try:
        operator()
    except RuntimeError as error:
        if reason not in str(error):
            raise
    else:
        raise AssertionError(f"Expected rejection for {reason}")


def truncate_preview():
    # Simulate a short file from a helper that reported success.
    open_file = Path.open

    def truncated(path, *args, **kwargs):
        if path == preview.frame:
            return BytesIO(b"short")
        return open_file(path, *args, **kwargs)

    return patch.object(Path, "open", truncated)


def check_retries():
    saved = preview.pixels
    glb = blend.with_suffix(".glb")
    if blend.stem == "reference":
        tree = bpy.data.materials["Polished copper"].node_tree
        noise = tree.nodes.new("ShaderNodeTexNoise")
        tree.links.new(noise.outputs["Color"], tree.nodes["Principled BSDF"].inputs["Base Color"])
        before = glb.read_bytes()
        reject(bpy.ops.export_scene.olivia, "Unsupported Noise Texture")
        tree.nodes.remove(noise)
        if before != glb.read_bytes():
            raise AssertionError("Rejected export changed the GLB")

    # Use the correct profile and names but point at another project's GLB.
    with TemporaryDirectory() as other:
        settings = glb.with_suffix(".mesh-settings").name
        mode = (Path(build) / settings).read_text().splitlines()[0]
        (Path(other) / settings).write_text(f"{mode}\n{Path(other) / glb.name}\n")
        (Path(other) / "CMakeCache.txt").write_bytes((Path(build) / "CMakeCache.txt").read_bytes())
        bpy.context.window_manager.olivia_build = other
        reject(bpy.ops.olivia.refresh, settings)
        bpy.context.window_manager.olivia_build = build

    mesh = preview.directory / f"desktop-{glb.stem}.omesh"
    original = mesh.read_bytes()
    try:
        mesh.write_bytes(original[:16])
        yield from refresh(mesh.name)
    finally:
        mesh.write_bytes(original)

    with truncate_preview():
        yield from refresh("read 5")
    if preview.pixels is not saved:
        raise AssertionError("Lost the last valid frame")
    yield from refresh()
    if preview.pixels != saved:
        raise AssertionError("Retry did not restore the original view")
    print("OLIVIA_RETRY passed")


def check_resize(area):
    texture = preview.texture
    view = area.spaces.active
    view.shading.type = "SOLID"
    yield 0.2
    # Splitting works even when the pointer is over an active editor region.
    with bpy.context.temp_override(area=area):
        bpy.ops.screen.area_split(direction="VERTICAL", factor=min(0.5, 800 / area.width))
    yield 0.2
    other = next(a for a in bpy.context.screen.areas if a.type == "VIEW_3D" and a != area)
    small = min((area, other), key=lambda a: a.width)
    small.spaces.active.shading.type = "RENDERED"
    for restore, target in ((False, small), (True, area)):
        if restore:
            with bpy.context.temp_override(area=area):
                bpy.ops.screen.area_join(source_xy=(area.x + 20, area.y + 20),
                                         target_xy=(other.x + 20, other.y + 20))
            view.shading.type = "RENDERED"
        yield 0.3
        region = next(r for r in target.regions if r.type == "WINDOW")
        expected = (960, 540) if restore else (region.width, round(region.width * 9 / 16))
        print(f"OLIVIA_SIZE {preview.rect}")
        if preview.rect[2:] != expected or (not restore and region.width >= 960):
            raise AssertionError(f"Unexpected resized frame {preview.rect}")
        if preview.texture is not texture:
            raise AssertionError("Redraw reuploaded the same frame")
    print("OLIVIA_RESIZE passed")


def settings(view):
    scene = bpy.context.scene
    return (scene.render.engine, view.shading.type, view.overlay.show_overlays,
            view.show_gizmo, scene.view_settings.view_transform, scene.view_settings.look,
            scene.view_settings.exposure, scene.view_settings.gamma, scene.render.dither_intensity,
            scene.display_settings.display_device, scene.display_settings.emulation)


def check_pending_save(view):
    wm = bpy.context.window_manager
    auto = script["auto_export"]
    glb = blend.with_suffix(".glb")
    original = glb.read_bytes()
    roughness = bpy.data.materials["Polished copper"].node_tree.nodes["Principled BSDF"].inputs["Roughness"]
    saved = settings(view)
    wm.olivia_auto_export = True
    for cancel in (True, False):
        if "FINISHED" not in bpy.ops.olivia.refresh():
            raise AssertionError("Refresh did not start")
        previous = None
        for value in (0.5, 0.75):
            roughness.default_value = value
            if "FINISHED" not in bpy.ops.wm.save_mainfile() or not auto.pending:
                raise AssertionError(f"Missing deferred export: {auto.message}")
            if previous and previous.exists():
                raise AssertionError("Leaked superseded export")
            previous = auto.pending[0]
        roughness.default_value = 0.125  # Never saved.
        if glb.read_bytes() != original or settings(view) != saved:
            raise AssertionError("Publication or viewport change during refresh")
        if cancel:
            wm.olivia_auto_export = False
            wm.olivia_auto_export = True
        while preview.process:
            yield 0.05
        if previous.exists() or auto.pending or auto.failed:
            raise AssertionError(f"Pending export cleanup failed: {auto.message}")
        if cancel and (glb.read_bytes() != original or preview.error):
            raise AssertionError("Disabled export reached the GLB or invalidated the preview")
    data = glb.read_bytes()
    model = json.loads(data[20:20 + int.from_bytes(data[12:16], "little")])
    copper = next(m for m in model["materials"] if m["name"] == "Polished copper")
    if copper["pbrMetallicRoughness"]["roughnessFactor"] != 0.75 or "Refresh" not in preview.error:
        raise AssertionError("Expected the latest saved copper and a stale preview")
    # The saved export can succeed even if the in-flight preview fails.
    # Keep the reason for that failure visible alongside the export status.
    if "FINISHED" not in bpy.ops.olivia.refresh():
        raise AssertionError("Refresh did not start")
    roughness.default_value = 0.25
    if "FINISHED" not in bpy.ops.wm.save_mainfile() or not auto.pending:
        raise AssertionError("Missing save during failed refresh")
    with truncate_preview():
        while preview.process:
            yield 0.05
    if "read 5" not in preview.error or auto.pending or auto.failed:
        raise AssertionError(f"Lost refresh error or pending export: {preview.error}, {auto.message}")
    wm.olivia_auto_export = False
    if glb.read_bytes() != original:
        raise AssertionError("Failed to restore original export")
    yield from refresh()
    print("OLIVIA_PENDING_SAVE passed")


def run():
    area = next(a for a in bpy.context.screen.areas if a.type == "VIEW_3D")
    region = next(r for r in area.regions if r.type == "WINDOW")
    if region.width < 960 or region.height < 540:
        raise RuntimeError(f"Viewport too small at {region.width} x {region.height}")
    view = area.spaces.active
    if "--checks" in flags:
        script["register"]()
        script["unregister"]()
    pending = None
    script["register"]()
    try:
        if "--checks" in flags:
            # Exercise changes made after registration but before entering Olivia.
            bpy.context.scene.render.engine = "BLENDER_WORKBENCH"
            view.show_gizmo = False
            yield 0.2
        original = settings(view)
        if bpy.types.TOPBAR_MT_file_export.draw._draw_funcs.count(script["menu"]) != 1:
            raise AssertionError("Expected one Olivia export entry")
        bpy.context.scene.render.engine = "OLIVIA"
        for panel in bpy.context.screen.areas:
            if panel.type == "PROPERTIES":
                panel.spaces.active.context = "RENDER"
        view.shading.type = "RENDERED"
        view.overlay.show_overlays = view.show_gizmo = False
        bpy.context.window_manager.olivia_build = build
        bpy.context.window_manager.olivia_config = config
        yield from refresh()
        span = capture(region, output)
        if "--checks" in flags:
            yield from check_resize(area)
            yield from check_retries()
        if "--save-checks" in flags:
            yield from check_pending_save(view)
        if "--copper" in flags:
            tree = bpy.data.materials["Polished copper"].node_tree
            tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.75
            if "FINISHED" not in bpy.ops.export_scene.olivia():
                raise AssertionError("Copper export failed")
            yield from refresh()
            rough = capture(region, output + "-copper")
            if not 0 < span < rough:
                raise AssertionError(f"Expected a broader reflection, got {span} to {rough}")
            print(f"OLIVIA_COPPER {span} to {rough} pixels")
        if "--checks" in flags:
            if "FINISHED" not in bpy.ops.olivia.refresh():
                raise AssertionError("Cannot start refresh before unregister")
            pending = preview.process
            directory = Path(preview.temp.name)
            yield 0.03
    finally:
        script["unregister"]()
    if pending and (pending.poll() is None or directory.exists()
                    or bpy.app.timers.is_registered(script["poll_preview"])):
        raise AssertionError("Cancelled refresh left a process, file or timer")
    if settings(view) != original or preview.texture or preview.process or preview.temp:
        raise AssertionError("Unregister left settings or resources behind")


def tick():
    try:
        return next(steps)
    except StopIteration:
        print("OLIVIA_CAPTURE passed", flush=True)
    except Exception:
        traceback.print_exc()
    bpy.ops.wm.quit_blender()


root = Path(__file__).resolve().parents[1]
blend = Path(bpy.data.filepath).resolve()
if bpy.app.background or not bpy.data.filepath or blend.parent == root / "examples/mesh_viewer":
    raise RuntimeError("Use foreground Blender on a copy of the viewer's .blend")
bpy.context.preferences.view.show_splash = False
build, output, config, *flags = sys.argv[sys.argv.index("--") + 1:]
Path(output).parent.mkdir(parents=True, exist_ok=True)
script = runpy.run_path(str(root / "tools/blender.py"))
preview = script["preview"]
steps = run()
bpy.app.timers.register(tick, first_interval=0.25)
