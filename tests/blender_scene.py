"""Test Olivia scene editing in a fresh background Blender session."""

from pathlib import Path
import runpy
from shutil import copyfile
from struct import pack, pack_into
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

import bpy


ROOT = Path(__file__).resolve().parents[1]
VIEWER = ROOT / "examples/mesh_viewer"
launch = runpy.run_path(str(ROOT / "tools/blender_scene.py"))["main"]


class BlenderScene(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory(prefix="Olivia ação ")
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)
        self.path = self.folder / "Cena renomeada.oscene"
        self.glb = self.folder / "marker.glb"
        self.lock = self.path.with_suffix(".oscene.tmp")
        copyfile(VIEWER / "marker.glb", self.glb)
        copyfile(VIEWER / "marker.oscene", self.path)
        self.original = self.path.read_bytes()

    def save(self):
        self.assertIn("FINISHED", bpy.ops.olivia.save_scene())
        self.assertFalse(self.lock.exists())

    def reject(self, error):
        previous = self.path.read_bytes()
        lock = self.lock.read_bytes() if self.lock.exists() else None
        with self.assertRaisesRegex(RuntimeError, error):
            bpy.ops.olivia.save_scene()
        self.assertEqual(self.path.read_bytes(), previous)
        self.assertEqual(self.lock.read_bytes() if self.lock.exists() else None, lock)

    def test_glb_only(self):
        blend = self.glb.with_suffix(".blend")
        copyfile(VIEWER / "marker.blend", blend)
        original = blend.read_bytes()
        launch([self.glb])
        self.assertFalse(bpy.data.filepath)
        self.assertEqual(list(bpy.data.objects.keys()), ["Marker"])
        self.assertEqual(bpy.context.object.type, "MESH")
        self.assertTrue(hasattr(bpy.types, "OLIVIA_PT_export"))
        self.assertFalse(bpy.context.window_manager.olivia_auto_export)
        self.assertEqual(blend.read_bytes(), original)

    def test_edit_and_reopen(self):
        launch([self.glb, self.path, "marker"])
        self.assertTrue(bpy.types.OLIVIA_PT_scene.poll(bpy.context))
        root, offset, mesh = (bpy.data.objects[n] for n in ("Root", "Offset", "Marker"))
        self.assertEqual((root.type, offset.type, mesh.type), ("EMPTY", "EMPTY", "MESH"))
        self.assertEqual((root.parent, offset.parent, mesh.parent), (None, root, root))
        self.save()
        self.assertEqual(self.path.read_bytes(), self.original)
        mesh.parent = offset
        mesh.location = (0.1, -0.3, 0.2)
        offset.scale = (0.5,) * 3
        mesh.scale = (1.5,) * 3
        self.save()
        expected = bytearray(self.original)
        pack_into("<f", expected, 124, 0.5)
        pack_into("<I16s4f", expected, 132, 2, b"Marker", 0.1, 0.2, 0.3, 1.5)
        self.assertEqual(self.path.read_bytes(), expected)
        launch([self.glb, self.path, "marker"])
        mesh = bpy.data.objects["Marker"]
        self.assertEqual(mesh.parent.name, "Offset")
        for value, target in zip(mesh.matrix_world.translation, (0.25, -0.15, 0.10)):
            self.assertAlmostEqual(value, target)
        self.assertEqual(tuple(mesh.matrix_world.to_scale()), (0.75,) * 3)

    def test_registered_alias_and_reverse_record_order(self):
        glb = self.folder / "outra fonte.glb"
        copyfile(VIEWER / "reference.glb", glb)
        header = pack("<4sIII32s", b"OSCN", 1, 2, 0xffffffff, b"alias_2")
        mesh = pack("<II16s4f", 0xffffffff, 7, b"Figure", -1000, 1000, -4, 0.01)
        root = pack("<II16s4f", 7, 0, b"Reference", 0, 0, 0, 1)
        self.path.write_bytes(header + mesh + root)
        launch([glb, self.path, "alias_2"])
        obj = bpy.data.objects["Figure"]
        self.assertGreater(len(obj.material_slots), 0)
        self.assertEqual(obj.parent.name, "Reference")
        self.assertEqual(tuple(obj.location), (-1000, 4, 1000))
        obj.name = "Artist's-mesh_2"
        self.save()
        renamed = mesh[:8] + b"Artist's-mesh_2\0" + mesh[24:]
        self.assertEqual(self.path.read_bytes(), header + renamed + root)

    def test_bad_input(self):
        for offset, value in [(0, b"?"), (4, b"\2"), (8, b"\x09"), (12, b"\4"),
                              (47, b"x"), (48, b"\0"), (88, b"\1"), (92, b"\0"),
                              (92, b"\2"), (92, b"\3"), (92, b"\xff"), (96, b"rOoT\0\0"),
                              (71, b"x"), (84, pack("<f", 101)), (112, pack("<f", float("nan"))),
                              (72, pack("<f", 1000)), (124, pack("<f", -1))]:
            with self.subTest(offset=offset, value=value):
                data = self.original[:offset] + value + self.original[offset + len(value):]
                self.path.write_bytes(data)
                with self.assertRaises(ValueError):
                    launch([self.glb, self.path, "marker"])
                self.assertEqual(self.path.read_bytes(), data)
        for data in (self.original[:47], self.original[:-1], self.original + b"x"):
            self.path.write_bytes(data)
            with self.assertRaises(ValueError):
                launch([self.glb, self.path, "marker"])
        self.path.write_bytes(self.original)
        with self.assertRaises(ValueError):
            launch([self.glb, self.path, "another_asset"])
        self.assertFalse(self.lock.exists())

    def test_bad_edits(self):
        launch([self.glb, self.path, "marker"])
        root, offset, mesh = (bpy.data.objects[n] for n in ("Root", "Offset", "Marker"))
        mesh.location.x = 1001
        self.reject("local")
        mesh.location.x = 1
        root.location.x = 1000
        self.reject("world")
        root.location.x = 0
        mesh.scale.z = 2
        self.reject("uniform")
        mesh.scale = (100,) * 3
        root.scale = (2,) * 3
        self.reject("world")
        root.scale = (1,) * 3
        mesh.rotation_euler.x = 0.1
        self.reject("rotation")
        mesh.rotation_euler.x = 0
        mesh.name = "roOt"
        self.reject("Duplicate")
        for name in (" leading", "trailing ", "á", "no.dot", "1234567890123456"):
            mesh.name = name
            self.reject("node name")
        mesh.name = "Marker"
        offset.parent = mesh
        self.reject("group")
        offset.parent = root
        mesh.parent = None
        self.reject("one root")
        mesh.parent = offset
        mesh.matrix_parent_inverse.translation.x = 1
        self.reject("Parent Inverse")
        mesh.matrix_parent_inverse.identity()
        self.save()
        bpy.data.objects.remove(mesh, do_unlink=True)
        self.reject("original scene objects")

    def test_conflict_and_retry(self):
        launch([self.glb, self.path, "marker"])
        mesh = bpy.data.objects["Marker"]
        mesh.location.x = 1
        self.lock.write_bytes(b"another writer")
        self.reject("oscene.tmp")
        self.lock.unlink()
        with patch.object(Path, "replace", side_effect=OSError("replacement failed")):
            self.reject("replacement failed")
        self.save()
        saved = self.path.read_bytes()
        self.assertNotEqual(saved, self.original)
        mesh.location.x = 2
        # Another writer finishes immediately before Blender claims the sibling.
        open_file = Path.open

        def race(path, mode, *args, **kwargs):
            if path == self.lock and mode == "xb":
                self.path.write_bytes(self.original)
            return open_file(path, mode, *args, **kwargs)

        with patch.object(Path, "open", race):
            with self.assertRaisesRegex(RuntimeError, "changed on disk"):
                bpy.ops.olivia.save_scene()
        self.assertEqual(self.path.read_bytes(), self.original)
        self.assertFalse(self.lock.exists())
        self.assertEqual(mesh.location.x, 2)
        self.reject("changed on disk")
        self.path.unlink()
        with self.assertRaises(RuntimeError):
            bpy.ops.olivia.save_scene()
        self.assertFalse(self.path.exists() or self.lock.exists())
        self.path.write_bytes(saved)
        self.save()
        self.assertEqual(self.path.read_bytes()[152:156], pack("<f", 2))

    def test_change_file(self):
        launch([self.glb, self.path, "marker"])
        bpy.data.objects["Marker"].location.x = 2
        scene = bpy.context.scene
        bpy.ops.scene.new(type="NEW")
        self.assertFalse(bpy.ops.olivia.save_scene.poll())
        bpy.context.window.scene = scene
        self.assertTrue(bpy.ops.olivia.save_scene.poll())
        bpy.ops.wm.save_as_mainfile(filepath=str(self.folder / "copy.blend"))
        self.assertFalse(bpy.ops.olivia.save_scene.poll())
        bpy.ops.wm.read_homefile(use_factory_startup=True, use_empty=True)
        self.assertFalse(bpy.ops.olivia.save_scene.poll())
        self.assertEqual(self.path.read_bytes(), self.original)


if not bpy.app.background or bpy.data.filepath:
    raise RuntimeError("Run in a fresh background Blender session")
suite = unittest.defaultTestLoader.loadTestsFromTestCase(BlenderScene)
if not unittest.TextTestRunner(verbosity=2).run(suite).wasSuccessful():
    raise RuntimeError("Olivia scene tests failed")
