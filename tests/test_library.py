"""Product-local C23 integration and publication checks (CA-43–51, CA-81–85)."""

from pathlib import Path
import os
import shutil
import stat
import subprocess
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from olivia import library


def git(root, *args):
    return subprocess.run(
        ["git", "-c", "user.name=Test", "-c", "user.email=test@example.com", *args],
        cwd=root, check=True, capture_output=True, text=True,
    ).stdout.strip()


class LibraryTests(unittest.TestCase):
    def setUp(self):
        parent = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.root, self.product = parent / "Olivia", parent / "Order import"
        self.product.mkdir()
        self.src = self.root / "stdlib"
        (self.src / "helpers").mkdir(parents=True)
        self.dest = self.product / "vendor/olivia"
        self.record = self.product / ".olivia/stdlib.md"
        self.files = ["stdlib/quantity.h"]
        sources = {
            "index.md": "# Available functions\n",
            "quantity.h": "bool valid_quantity(int value);\n",
            "quantity.c": (
                '/*\n#include "irrelevant.h"\n*/\n'
                '#include "quantity.h"\n'
                '# include /* library */ "helpers/bounds.h" // transitive\n'
                "bool valid_quantity(int value) { return nonnegative(value); }\n"
            ),
            "helpers/bounds.h": "bool nonnegative(int value);\n",
            "helpers/bounds.c": (
                '#include "bounds.h"\n#include <limits.h>\n'
                "bool nonnegative(int value) { return value >= 0; }\n"
            ),
            "irrelevant.h": "int date(void);\n",
        }
        for path, data in sources.items():
            (self.src / path).write_bytes(data.encode())

    def commit(self, message="Revision"):
        if not (self.root / ".git").exists():
            git(self.root, "init", "-q")
            git(self.root, "config", "core.autocrlf", "false")
        git(self.root, "add", "--", "stdlib")
        git(self.root, "commit", "-qm", message)
        return git(self.root, "rev-parse", "HEAD")

    def integrate(self, revision=None):
        library.integrate(self.root, self.product, "order", revision, self.files)

    def verify(self, revision=None):
        library.verify(self.root, self.product, "order", revision, self.files)

    def test_selected_files_and_dependencies(self):
        """A public header brings its implementation and nested helper, excluding unrelated files."""
        self.assertIsNone(library.pinned(self.product))
        library.check_sources(self.root)
        self.integrate()
        self.verify()
        expected = {"quantity.c", "quantity.h", "helpers/bounds.c", "helpers/bounds.h"}
        self.assertEqual({f.relative_to(self.dest).as_posix()
                          for f in self.dest.rglob("*") if f.is_file()}, expected)
        record = self.record.read_text(encoding="utf-8")
        self.assertIn("pending", record)
        self.assertIn("order", record)
        for path in expected:
            self.assertIn(f"vendor/olivia/{path}", record)
            self.assertIn(f"stdlib/{path}", record)
        row = next(line for line in record.splitlines() if "vendor/olivia/quantity.c" in line)
        self.assertIn("stdlib/helpers/bounds.h", row)
        self.assertNotIn("irrelevant", record)

    def test_c23_digit_separators_before_comments(self):
        """A separator must not start a character constant ending inside a block comment."""
        for value in ["1'000", "0xA'BC", "0b10'01", "1.2'3", "1e+1'2", "u8'x'"]:
            with self.subTest(value=value):
                (self.src / "quantity.c").write_bytes((
                    f"const double limit = {value}; /* Don't enable\n"
                    '#include "irrelevant.h"\n*/\n'
                    '#include "helpers/bounds.h"\n'
                ).encode())
                self.integrate()
                self.assertFalse((self.dest / "irrelevant.h").exists())
                self.assertTrue((self.dest / "helpers/bounds.h").is_file())

    def test_current_requires_a_complete_pinned_record(self):
        self.assertIsNone(library.validate_current(self.root, self.product))
        self.integrate()
        self.assertIsNone(library.pinned(self.product))
        with self.assertRaisesRegex(library.LibraryError, "pending"):
            library.validate_current(self.root, self.product)
        self.record.unlink()
        with self.assertRaises(library.LibraryError):
            library.validate_current(self.root, self.product)

    def test_current_reconstructs_dependencies_and_files_from_the_pin(self):
        revision = self.commit()
        self.integrate(revision)
        (self.src / "quantity.c").write_bytes(b"int changed;\n")
        self.assertEqual(library.validate_current(self.root, self.product), revision)
        original = self.record.read_bytes()
        self.record.write_bytes(original.replace(b"`stdlib/helpers/bounds.h`, ", b""))
        self.assertEqual(library.pinned(self.product), revision)
        with self.assertRaisesRegex(library.LibraryError, "dependenc"):
            library.validate_current(self.root, self.product)
        self.record.write_bytes(original)
        extra = self.dest / "irrelevant.h"
        extra.touch()
        with self.assertRaisesRegex(library.LibraryError, "irrelevant.h"):
            library.validate_current(self.root, self.product)
        extra.unlink()
        helper = self.dest / "helpers/bounds.c"
        helper.write_bytes(b"/* patched */")
        with self.assertRaisesRegex(library.LibraryError, "bounds.c"):
            library.validate_current(self.root, self.product)
        helper.unlink()
        with self.assertRaisesRegex(library.LibraryError, "bounds.c"):
            library.validate_current(self.root, self.product)

    def test_restore_uses_original_commit_and_record_bytes(self):
        revision = self.commit()
        self.integrate(revision)
        original = self.record.read_bytes()
        (self.src / "quantity.c").write_bytes(b"int changed;\n")
        for newline in [b"\n", b"\r\n"]:
            with self.subTest(newline=newline):
                saved = original.replace(b"\n", newline)
                library.integrate(self.root, self.product, "later", None, ["stdlib/irrelevant.h"])
                library.restore(self.root, self.product, saved.decode())
                self.assertEqual(self.record.read_bytes(), saved)
                self.verify(revision)

    def test_restore_without_prior_pin_removes_only_managed_files(self):
        self.integrate()
        extra = self.dest / "unmanaged.h"
        extra.touch()
        with self.assertRaisesRegex(library.LibraryError, "unmanaged.h"):
            library.restore(self.root, self.product, None)
        extra.unlink()
        self.verify()
        library.restore(self.root, self.product, None)
        self.assertFalse(self.record.exists())
        self.assertIsNone(library.validate_current(self.root, self.product))

    def test_restore_rejects_unsaved_files_even_if_they_match_the_old_pin(self):
        revision = self.commit()
        self.integrate(revision)
        saved = self.record.read_text(encoding="utf-8")
        library.integrate(self.root, self.product, "later", None, ["stdlib/irrelevant.h"])
        extra = self.dest / "quantity.c"
        extra.write_bytes((self.src / "quantity.c").read_bytes())
        with self.assertRaisesRegex(library.LibraryError, "Unmanaged"):
            library.restore(self.root, self.product, saved)
        self.assertEqual(extra.read_bytes(), (self.src / "quantity.c").read_bytes())
        extra.unlink()
        library.verify(self.root, self.product, "later", None, ["stdlib/irrelevant.h"])

    def test_pins_and_updates_are_local(self):
        """A second product can adopt another revision without changing the first product's bytes."""
        old = self.commit()
        (self.src / "quantity.c").write_bytes(b'#include "quantity.h"\n')
        new = self.commit("Drop helper")
        self.integrate(old)
        self.verify(old)
        other = self.product.parent / "Other"
        other.mkdir()
        library.integrate(self.root, other, "two", new, self.files)
        self.assertEqual(library.pinned(other), new)
        self.assertEqual(library.pinned(self.product), old)
        self.assertTrue((self.dest / "helpers/bounds.c").exists())
        self.assertFalse((other / "vendor/olivia/helpers/bounds.c").exists())
        self.integrate(new)
        self.assertFalse((self.dest / "helpers/bounds.c").exists())
        self.verify(new)

    def test_add_files_from_same_hash(self):
        """Adopting another function keeps the approved hash and replaces the full record."""
        revision = self.commit()
        self.integrate(revision)
        files = self.files + ["stdlib/irrelevant.h"]
        library.integrate(self.root, self.product, "more", revision, files)
        library.verify(self.root, self.product, "more", revision, files)
        self.assertEqual(library.pinned(self.product), revision)
        self.assertIn("more", self.record.read_text(encoding="utf-8"))

    def test_finalization_rechecks_content_and_is_idempotent(self):
        """An unrelated newer commit cannot replace the exact approved and reviewed revision."""
        self.integrate()
        reviewed = self.commit()
        (self.src / "quantity.h").write_bytes(b"int updated(int value);\n")
        other = self.commit("Different implementation")
        with self.assertRaises(library.LibraryError):
            library.finalize(self.root, self.product, "order", other, self.files)
        self.assertIsNone(library.pinned(self.product))
        for _ in range(2):
            library.finalize(self.root, self.product, "order", reviewed, self.files)
            self.assertEqual(library.pinned(self.product), reviewed)
            self.verify(reviewed)

    def test_mixed_bytes_extras_and_metadata_are_rejected(self):
        """The reviewer catches a patched local copy, surplus file or incorrect dependency record."""
        self.integrate()
        helper = self.dest / "helpers/bounds.c"
        data = helper.read_bytes()
        helper.write_bytes(b"/* bad copy */")
        with self.assertRaises(library.LibraryError):
            self.verify()
        helper.write_bytes(data)
        extra = self.dest / "extra.h"
        extra.touch()
        with self.assertRaises(library.LibraryError):
            self.verify()
        with self.assertRaises(library.LibraryError):
            self.integrate()
        self.assertTrue(extra.exists())
        extra.unlink()
        self.record.write_bytes(self.record.read_bytes().replace(b"stdlib/helpers", b"stdlib/somewhere"))
        with self.assertRaises(library.LibraryError):
            self.verify()

    def test_unsafe_or_unapproved_inputs(self):
        """Each invalid path, noncommit or language fails before any product writes."""
        for files in [None, [], "stdlib/quantity.h"]:
            with self.subTest(files=files), self.assertRaises(library.LibraryError):
                library.integrate(self.root, self.product, "one", None, files)
        for path in ["stdlib/../escape.c", "stdlib//x.h", "stdlib/X.cpp", "stdlib/index.md",
                     "/stdlib/x.h", r"stdlib\unsafe.h", "stdlib/aux.h", "stdlib/missing.h"]:
            with self.subTest(path=path), self.assertRaises(library.LibraryError):
                library.integrate(self.root, self.product, "one", None, [path])
        for version in ["HEAD", "main", "0" * 40, True]:
            with self.subTest(version=version), self.assertRaises(library.LibraryError):
                self.integrate(version)
        (self.src / "other.py").touch()
        with self.assertRaises(library.LibraryError):
            library.check_sources(self.root)
        self.assertFalse(any(self.product.iterdir()))

    def test_unsafe_or_unresolved_includes(self):
        """Missing, computed or external local includes block adoption without partial copies."""
        for include in ['"missing.h"', '"../outside.h"', '"../stdlib/quantity.h"',
                        '"/etc/header.h"', "HEADER_MACRO",
                        '<../bad.h>', '<quantity.h>', '"C:/tmp/bad.h"', '"helpers/bounds.c"']:
            (self.src / "quantity.c").write_bytes(f"#include {include}\n".encode())
            with self.subTest(include=include), self.assertRaises(library.LibraryError):
                self.integrate()
        self.assertFalse(any(self.product.iterdir()))

    def test_case_only_rename_preserves_previous_selection(self):
        """A case-only rename would delete the fresh copy on Windows, so fail before writing."""
        self.integrate()
        previous = self.record.read_bytes()
        src = self.src / "quantity.h"
        src.rename(src.with_name("renamed.h"))
        src.with_name("renamed.h").rename(src.with_name("Quantity.h"))
        with self.assertRaisesRegex(library.LibraryError, "Case collision"):
            library.integrate(self.root, self.product, "renamed", None, ["stdlib/Quantity.h"])
        self.assertEqual(previous, self.record.read_bytes())
        self.assertTrue((self.dest / "quantity.h").is_file())

    def test_symlink_cannot_redirect_vendor(self):
        """An existing vendor link must not redirect writes into a different repository."""
        if os.name == "nt":
            # Restricted Windows accounts cannot create links. Model a junction's lstat result.
            lstat = Path.lstat

            def junction(path):
                if path == self.product / "vendor":
                    return SimpleNamespace(st_mode=stat.S_IFDIR,
                                           st_file_attributes=stat.FILE_ATTRIBUTE_REPARSE_POINT)
                return lstat(path)

            self.enterContext(patch.object(Path, "lstat", junction))
        else:
            (self.product / "vendor").symlink_to(self.root, target_is_directory=True)
        with self.assertRaisesRegex(library.LibraryError, "Linked library path"):
            self.integrate()
        with self.assertRaisesRegex(library.LibraryError, "Linked library path"):
            library.restore(self.root, self.product, None)
        self.assertFalse((self.root / "olivia").exists())

    def test_c23_without_checkout(self):
        """A clean product builds and runs the -1, 0 and 1 example without any Olivia checkout."""
        compiler = os.environ.get("CC") or shutil.which("clang") or shutil.which("cc")
        if not compiler:
            self.skipTest("Set CC to a C23 compiler to run the isolated build")
        self.integrate()
        self.root.rename(self.root.with_name("removed"))
        (self.product / "main.c").write_bytes(
            b'#include "vendor/olivia/quantity.h"\n'
            b"int main(void) { return valid_quantity(-1) || !valid_quantity(0) || !valid_quantity(1); }\n"
        )
        exe = self.product / "orders.exe"
        subprocess.run([compiler, "-std=c23", "-pedantic-errors", "main.c",
                        "vendor/olivia/quantity.c", "vendor/olivia/helpers/bounds.c", "-o", str(exe)],
                       cwd=self.product, check=True)
        subprocess.run([str(exe)], cwd=self.product, check=True)
