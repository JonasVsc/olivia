"""Register manual and on-save Olivia exports and viewport preview in Blender."""

import os
from pathlib import Path
import signal
import subprocess
from tempfile import NamedTemporaryFile, TemporaryDirectory, TemporaryFile
from textwrap import wrap
from time import perf_counter

import bpy
from bpy.app.handlers import persistent
import gpu
from gpu_extras.presets import draw_texture_2d
import numpy as np

if os.name == "nt":
    import ctypes
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.CreateJobObjectW.restype = ctypes.c_void_p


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


def prepare_export(context, *, saved=False):
    blend = Path(bpy.data.filepath)
    if blend.suffix.lower() != ".blend":
        raise ValueError("Save the .blend before exporting")
    objects = context.scene.objects
    editing = saved and context.mode == "EDIT_MESH"
    if (context.mode != "OBJECT" and not editing) or len(objects) != 1 or objects[0].type != "MESH":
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
        # glTF needs object data. Keep both mode switches out of the
        # undo stack and restore Edit Mode even on exporter failure.
        if editing and "FINISHED" not in bpy.ops.object.mode_set("EXEC_DEFAULT", False, mode="OBJECT"):
            raise RuntimeError("Cannot leave Edit Mode for export")
        try:
            result = bpy.ops.export_scene.gltf(
                filepath=str(temporary), check_existing=False, export_format="GLB",
                use_active_scene=True, export_yup=True,
                export_materials="EXPORT" if pbr else "NONE",
                export_normals=pbr, export_texcoords=pbr, export_tangents=False,
                export_animations=False, export_skins=False, export_morph=False,
                export_draco_mesh_compression_enable=False, export_meshopt_compression_enable=False,
            )
        finally:
            if editing and "FINISHED" not in bpy.ops.object.mode_set("EXEC_DEFAULT", False, mode="EDIT"):
                raise RuntimeError("Cannot restore Edit Mode after export")
        if "FINISHED" not in result or not temporary.stat().st_size:
            raise ValueError(f"glTF export failed for {path}")
        return temporary, path
    except Exception:
        temporary.unlink(missing_ok=True)
        raise


def publish_export(temporary, path):
    try:
        temporary.replace(path)
    finally:
        temporary.unlink(missing_ok=True)
    preview.error = "Export changed. Click Refresh." if preview.pixels else ""
    return path


class AutoExport:
    def __init__(self):
        self.source = None
        self.pending = None
        self.busy = False
        self.message = ""
        self.failed = False

    def discard(self):
        if self.pending:
            temporary, _ = self.pending
            self.pending = None
            try:
                temporary.unlink(missing_ok=True)
            except OSError as error:
                # A locked temporary must not prevent preview shutdown.
                self.report(f"Cannot remove pending export: {error}", True)

    def select(self, enabled):
        self.source = None
        if enabled:
            blend = Path(bpy.data.filepath)
            if blend.suffix.lower() == ".blend":
                self.source = blend
        self.message = ""
        self.failed = False
        self.discard()

    def report(self, message, failed=False):
        self.message = message
        self.failed = failed
        print(f"Olivia: {message}", flush=True)

    def publish(self):
        if not self.pending or preview.process:
            return
        if self.source != Path(bpy.data.filepath):
            self.discard()
            return
        prepared = self.pending
        self.pending = None
        try:
            path = publish_export(*prepared)
            self.report(f"Exported {path}")
        except OSError as error:
            self.report(f"Saved .blend. Export failed: {error}", True)

    def saved(self, destination):
        # Save Copy reports the copy as destination while the active
        # path still points to the original. Require all three to agree.
        if (self.busy or not self.source or not destination
                or Path(destination) != self.source or Path(bpy.data.filepath) != self.source):
            return
        self.busy = True
        try:
            # Capture the saved state now. Only publication can wait for
            # a running preview, since edits may resume immediately.
            self.discard()
            self.pending = prepare_export(bpy.context, saved=True)
            if preview.process:
                self.report("Saved. Waiting for Olivia Preview to finish.")
            else:
                self.publish()
        except Exception as error:
            self.report(f"Saved .blend. Export failed: {error}", True)
        finally:
            self.busy = False


auto_export = AutoExport()


class OLIVIA_PT_export(bpy.types.Panel):
    bl_label = "Olivia Export"
    bl_space_type = "VIEW_3D"
    bl_region_type = "UI"
    bl_category = "Olivia"

    def draw(self, context):
        layout = self.layout
        control = layout.row()
        blend = Path(bpy.data.filepath)
        control.enabled = blend.suffix.lower() == ".blend"
        control.prop(context.window_manager, "olivia_auto_export")
        if not control.enabled:
            layout.label(text="Save the .blend first")
            return
        width = max(12, int(context.region.width / (8 * context.preferences.system.ui_scale)) - 4)
        destination = str(blend.with_suffix(".glb"))
        exported = auto_export.message == f"Exported {destination}"
        layout.label(text="Exported" if exported else "Export destination")
        for line in wrap(destination, width):
            layout.label(text=line, translate=False)
        if auto_export.message and not exported:
            status = layout.column()
            status.alert = auto_export.failed
            for line in wrap(auto_export.message, width):
                status.label(text=line, translate=False)


class EXPORT_SCENE_OT_olivia(bpy.types.Operator):
    bl_idname = "export_scene.olivia"
    bl_label = "Export to Olivia"
    bl_description = "Replace the GLB beside the saved Blender file for Olivia"

    def execute(self, context):
        if preview.process:
            self.report({"ERROR"}, "Wait for Olivia to finish refreshing")
            return {"CANCELLED"}
        try:
            auto_export.discard()
            path = publish_export(*prepare_export(context))
        except (ValueError, OSError, RuntimeError) as error:
            preview.error = str(error)
            auto_export.report(str(error), True)
            self.report({"ERROR"}, str(error))
            return {"CANCELLED"}
        auto_export.report(f"Exported {path}")
        self.report({"INFO"}, auto_export.message)
        return {"FINISHED"}


WIDTH, HEIGHT = 960, 540
CONFIGS = ("Release", "RelWithDebInfo", "Debug", "MinSizeRel")


def viewer_directory(build, config):
    # A reconfigured tree can still contain settings and outputs for the
    # other model. Check the active profile before trusting those paths.
    cache = (build / "CMakeCache.txt").read_text(encoding="utf-8")
    options = {line.partition(":")[0]: line.partition("=")[2]
               for line in cache.splitlines() if line and not line.startswith(("#", "//"))}
    enabled = ("1", "ON", "TRUE", "YES", "Y")
    if options.get("VIEWER_SCENE", "").upper() not in enabled:
        raise ValueError(f"Configure {build} with VIEWER_SCENE=ON")
    pbr = options.get("VIEWER_PBR", "").upper() in enabled
    name = "reference" if pbr else "marker"
    settings = build / f"{name}.mesh-settings"
    lines = settings.read_text(encoding="utf-8").splitlines()
    blend = Path(bpy.data.filepath)
    if blend.suffix.lower() != ".blend":
        raise ValueError("Open the viewer's saved .blend")
    if (len(lines) != 2 or lines[0] != ("desktop-pbr" if pbr else "desktop")
            or Path(lines[1]).resolve() != blend.with_suffix(".glb").resolve()):
        raise ValueError(f"{settings} does not select the desktop export for {blend}")
    scene = (build / f"{name}.oscene.settings").read_text(encoding="utf-8").strip()
    if Path(scene).resolve() != blend.with_suffix(".oscene").resolve():
        raise ValueError(f"Wrong scene for {blend} in {build}")
    configs = options.get("CMAKE_CONFIGURATION_TYPES", "")
    if config not in (configs.split(";") if configs else [options.get("CMAKE_BUILD_TYPE")]):
        raise ValueError(f"Configuration {config} is unavailable in {build}")
    return build / config if configs else build


class Preview:
    def __init__(self):
        self.build = ""
        self.process = self.temp = self.log = self.job = None
        self.pixels = self.texture = None
        self.generation = self.drawn = 0
        self.scene = None
        self.colors = {}
        self.rect = None
        self.error = ""

    def launch(self, command, cwd):
        # A file keeps large compiler diagnostics from blocking a pipe.
        # Let the OS delete it on the last close, even if a cancelled
        # compiler still has an inherited handle while Blender shuts down.
        self.log = TemporaryFile()
        self.process = subprocess.Popen(
            command, cwd=cwd, stdin=subprocess.DEVNULL, stdout=self.log,
            stderr=subprocess.STDOUT, start_new_session=True,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        if self.job:
            handle = ctypes.c_void_p(self.process._handle)
            if not kernel.AssignProcessToJobObject(self.job, handle):
                error = ctypes.WinError(ctypes.get_last_error())
                if self.process.poll() is None:
                    raise error

    def start(self, context):
        self.started = perf_counter()
        self.error = ""
        if not self.build or not Path(self.build).is_absolute():
            raise ValueError("Select a trusted, absolute viewer build directory")
        self.project = Path(self.build)
        self.request = context.scene.session_uid
        self.config = context.window_manager.olivia_config
        self.directory = viewer_directory(self.project, self.config)
        self.temp = TemporaryDirectory(prefix="olivia-")
        if os.name == "nt":
            self.job = ctypes.c_void_p(kernel.CreateJobObjectW(None, None))
            if not self.job:
                raise ctypes.WinError(ctypes.get_last_error())
        self.frame = Path(self.temp.name) / "preview.rgba"
        self.built = None
        self.launch(["cmake", "--build", str(self.project), "--config", self.config,
                     "--target", "olivia_preview"], self.project)
        bpy.app.timers.register(poll_preview, first_interval=0.01)

    def advance(self):
        self.log.seek(0)
        output = self.log.read().decode("utf-8", errors="replace").strip()
        self.log.close()
        self.log = None
        print(output, flush=True)
        if self.process.returncode:
            raise RuntimeError(f"{self.project}: {output or self.process.returncode}")
        if self.built is None:
            self.built = perf_counter()
            if viewer_directory(self.project, self.config) != self.directory:
                raise ValueError(f"Build configuration changed in {self.project}")
            helper = "olivia_preview.exe" if os.name == "nt" else "olivia_preview"
            self.launch([self.directory / helper, self.frame], self.directory)
            return
        rendered = perf_counter()
        size = WIDTH * HEIGHT * 4
        with self.frame.open("rb") as file:
            pixels = file.read(size + 1)
        if len(pixels) != size:
            raise ValueError(f"Expected {size} bytes from {self.frame}, read {len(pixels)}")
        self.close()
        self.scene = self.request
        self.pixels = pixels
        self.timings = self.started, self.built, rendered
        self.generation += 1

    def close(self):
        if self.process and self.process.poll() is None:
            # Also stop children of CMake before releasing their log.
            if os.name == "nt":
                if self.job:
                    kernel.TerminateJobObject(self.job, 1)
                self.process.kill()
            else:
                try:
                    os.killpg(self.process.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
            self.process.wait()
        self.process = None
        if self.job:
            kernel.CloseHandle(self.job)
            self.job = None
        if self.log:
            self.log.close()
            self.log = None
        if self.temp:
            self.temp.cleanup()
            self.temp = None


preview = Preview()


def choose_build(wm, value):
    # A browse dialog may return a path relative to this .blend.
    preview.build = bpy.path.abspath(value)


def changed_selection(wm, context):
    if preview.pixels or preview.process:
        preview.error = "Build selection changed. Click Refresh."


def poll_preview():
    if preview.process.poll() is None:
        return 0.01
    try:
        if preview.error:
            preview.close()
        else:
            preview.advance()
    except (OSError, RuntimeError, ValueError) as error:
        preview.error = str(error)
        print(f"Olivia refresh failed: {error}", flush=True)
        preview.close()
    if preview.process:
        return 0.01
    # A successful deferred export invalidates the frame, but a failed
    # refresh has a more specific diagnostic for the preview panel.
    refresh_error = preview.error
    auto_export.publish()
    if refresh_error:
        preview.error = refresh_error
    update_display()
    for window in bpy.context.window_manager.windows:
        for area in window.screen.areas:
            if area.type in {"VIEW_3D", "PROPERTIES"}:
                area.tag_redraw()
    return None


class OLIVIA_OT_refresh(bpy.types.Operator):
    bl_idname = "olivia.refresh"
    bl_label = "Refresh"
    bl_description = "Build and run olivia_preview for this trusted viewer build"

    @classmethod
    def poll(cls, context):
        return context.engine == "OLIVIA" and preview.process is None

    def execute(self, context):
        try:
            preview.start(context)
        except (OSError, ValueError, RuntimeError) as error:
            preview.close()
            preview.error = str(error)
            self.report({"ERROR"}, str(error))
            return {"CANCELLED"}
        return {"FINISHED"}


class OLIVIA_PT_preview(bpy.types.Panel):
    bl_label = "Olivia Preview"
    bl_space_type = "PROPERTIES"
    bl_region_type = "WINDOW"
    bl_context = "render"

    @classmethod
    def poll(cls, context):
        return context.engine == "OLIVIA"

    def draw(self, context):
        layout = self.layout
        layout.label(text="Choose a trusted viewer build")
        controls = layout.column()
        controls.enabled = preview.process is None
        controls.label(text="Build Directory")
        controls.prop(context.window_manager, "olivia_build", text="")
        controls.label(text="Configuration")
        controls.prop(context.window_manager, "olivia_config", text="")
        controls.operator("olivia.refresh", icon="FILE_REFRESH")
        if preview.process:
            layout.label(text="Refreshing…")
        elif preview.error:
            if preview.pixels:
                layout.label(text="Previous frame is stale", icon="ERROR")
            line = preview.error.splitlines()[-1]
            layout.label(text=line, icon="ERROR")
            if len(preview.error) > 38:
                layout.label(text="See the system console for details")
        else:
            layout.label(text="Rendered view • Last export • Saved placement")


class OliviaEngine(bpy.types.RenderEngine):
    bl_idname = "OLIVIA"
    bl_label = "Olivia"
    bl_use_postprocess = False

    def render(self, depsgraph):
        self.report({"ERROR"}, "Olivia supports only the Rendered viewport")

    def view_update(self, context, depsgraph):
        pass  # Changes reach the viewer only through Refresh.

    def view_draw(self, context, depsgraph):
        gpu.state.active_framebuffer_get().clear(color=(0.02, 0.02, 0.02, 1))
        if context.scene.session_uid != preview.scene:
            return
        new = preview.generation != preview.drawn
        if new:
            # GPUTexture in Blender 5.3 requires a float upload, even for RGBA8.
            values = np.frombuffer(preview.pixels, dtype=np.uint8).astype(np.float32)
            values *= 1 / 255
            data = gpu.types.Buffer("FLOAT", len(values), values)
            preview.texture = gpu.types.GPUTexture((WIDTH, HEIGHT), format="RGBA8", data=data)
        region = context.region
        scale = min(1, region.width / WIDTH, region.height / HEIGHT)
        w, h = round(WIDTH * scale), round(HEIGHT * scale)
        x, y = (region.width - w) // 2, (region.height - h) // 2
        # Olivia already encoded sRGB. Draw without Blender's view transform,
        # reflecting the top-down rows exactly once.
        draw_texture_2d(preview.texture, (x, y + h), w, -h)
        preview.rect = x, y, w, h
        if new:
            end = perf_counter()
            started, built, rendered = preview.timings
            preview.drawn = preview.generation
            print(f"OLIVIA_PREVIEW build_ms={(built-started)*1000:.3f} "
                  f"helper_ms={(rendered-built)*1000:.3f} "
                  f"display_ms={(end-rendered)*1000:.3f} "
                  f"total_ms={(end-started)*1000:.3f}", flush=True)


def menu(self, context):
    self.layout.operator(EXPORT_SCENE_OT_olivia.bl_idname)


def update_display(restore=False):
    # Blender applies the scene's view transform even to custom engines.
    # Use Raw only for a loaded preview, and never save these overrides.
    for scene in bpy.data.scenes:
        key = scene.session_uid
        view = scene.view_settings
        if not restore and key == preview.scene and scene.render.engine == "OLIVIA":
            if key not in preview.colors:
                preview.colors[key] = (view.view_transform, view.look, view.exposure, view.gamma,
                                       view.use_curve_mapping, view.use_white_balance,
                                       scene.render.dither_intensity)
            settings = "Raw", "None", 0, 1, False, False, 0
        elif key in preview.colors:
            settings = preview.colors.pop(key)
        else:
            continue
        (view.view_transform, view.look, view.exposure, view.gamma, view.use_curve_mapping,
         view.use_white_balance, scene.render.dither_intensity) = settings


@persistent
def reset_preview(*args):
    auto_export.select(False)
    if bpy.app.timers.is_registered(poll_preview):
        bpy.app.timers.unregister(poll_preview)
    bpy.msgbus.clear_by_owner(preview)
    update_display(restore=True)
    preview.close()
    preview.__init__()


def viewports(screens):
    for screen in screens:
        for area in screen.areas:
            if area.type == "VIEW_3D":
                yield area.spaces.active


def view_state(v):
    return v.shading.type, v.overlay.show_overlays, v.show_gizmo


def restore_views(states):
    for view in viewports(bpy.data.screens):
        state = states.get(view.as_pointer())
        if state and state != view_state(view):
            view.shading.type, view.overlay.show_overlays, view.show_gizmo = state


def track_settings():
    # The artist can change engines, workspaces or view settings after
    # registration. Remember the most recent choices outside Olivia.
    preview.engines.update({s.session_uid: s.render.engine for s in bpy.data.scenes
                            if s.render.engine != "OLIVIA"})
    screens = (w.screen for w in bpy.context.window_manager.windows
               if w.scene.render.engine != "OLIVIA")
    preview.views.update({v.as_pointer(): view_state(v) for v in viewports(screens)})
    update_display()


@persistent
def save_settings(*args):
    preview.file = bpy.data.filepath
    preview.engines = {s.session_uid: s.render.engine for s in bpy.data.scenes
                       if s.render.engine != "OLIVIA"}
    preview.views = {v.as_pointer(): view_state(v) for v in viewports(bpy.data.screens)}
    preview.active = set()
    preview.rendered = {}
    for key in ((bpy.types.RenderSettings, "engine"), (bpy.types.Window, "workspace"),
                (bpy.types.View3DShading, "type"), (bpy.types.SpaceView3D, "show_gizmo"),
                (bpy.types.View3DOverlay, "show_overlays")):
        bpy.msgbus.subscribe_rna(key=key, owner=preview, args=(), notify=track_settings)


@persistent
def before_save(*args):
    update_display(restore=True)
    # This engine exists only for the current session. Save the original
    # engine and view so the .blend opens normally without the script.
    preview.active = {s.session_uid for s in bpy.data.scenes if s.render.engine == "OLIVIA"}
    screens = (w.screen for w in bpy.context.window_manager.windows
               if w.scene.session_uid in preview.active)
    preview.rendered = {v.as_pointer(): view_state(v) for v in viewports(screens)
                        if v.shading.type == "RENDERED" and v.as_pointer() in preview.views}
    restore_views({k: preview.views[k] for k in preview.rendered})
    for scene in bpy.data.scenes:
        if scene.session_uid in preview.active:
            scene.render.engine = preview.engines.get(scene.session_uid, "BLENDER_EEVEE")


@persistent
def check_file(*args):
    if bpy.data.filepath != preview.file:
        reset_preview()
        save_settings()
    else:
        for scene in bpy.data.scenes:
            if scene.session_uid in preview.active:
                scene.render.engine = "OLIVIA"
        restore_views(preview.rendered)
        update_display()


@persistent
def saved(destination=None, *args):
    check_file()
    auto_export.saved(destination)


@persistent
def save_failed(*args):
    check_file()
    if auto_export.source:
        auto_export.report("Blender save failed. No new export.", True)


classes = (EXPORT_SCENE_OT_olivia, OLIVIA_PT_export, OliviaEngine, OLIVIA_OT_refresh, OLIVIA_PT_preview)
handlers = ((bpy.app.handlers.load_pre, reset_preview), (bpy.app.handlers.exit_pre, reset_preview),
            (bpy.app.handlers.load_post, save_settings), (bpy.app.handlers.save_pre, before_save),
            (bpy.app.handlers.save_post, saved), (bpy.app.handlers.save_post_fail, save_failed))


def register():
    if hasattr(bpy.types, "EXPORT_SCENE_OT_olivia"):
        return
    save_settings()
    for cls in classes:
        bpy.utils.register_class(cls)
    # Store the trusted path in this session, never in the .blend.
    bpy.types.WindowManager.olivia_auto_export = bpy.props.BoolProperty(
        name="Auto Export on Save", options={"SKIP_SAVE"},
        description="Replace the adjacent GLB after saving this .blend in this session",
        get=lambda wm: auto_export.source is not None, set=lambda wm, value: auto_export.select(value))
    bpy.types.WindowManager.olivia_build = bpy.props.StringProperty(
        name="Build Directory", subtype="DIR_PATH", options={"SKIP_SAVE"},
        get=lambda wm: preview.build, set=choose_build, update=changed_selection)
    bpy.types.WindowManager.olivia_config = bpy.props.EnumProperty(
        name="Configuration", items=[(c, c, "") for c in CONFIGS], options={"SKIP_SAVE"},
        update=changed_selection)
    bpy.types.TOPBAR_MT_file_export.append(menu)
    for callbacks, handler in handlers:
        callbacks.append(handler)


def unregister():
    before_save()
    reset_preview()
    for callbacks, handler in handlers:
        callbacks.remove(handler)
    bpy.types.TOPBAR_MT_file_export.remove(menu)
    del bpy.types.WindowManager.olivia_auto_export
    del bpy.types.WindowManager.olivia_config
    del bpy.types.WindowManager.olivia_build
    for cls in reversed(classes):
        bpy.utils.unregister_class(cls)


if __name__ == "__main__" and not hasattr(bpy.types, "EXPORT_SCENE_OT_olivia"):
    register()
