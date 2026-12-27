"""Reading paths must be safe before the first agent starts or any work resumes."""

import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from olivia import graph


def required(*names):
    return "## Mandatory reading\n\n" + "".join(f"- Read [guide]({name}).\n" for name in names)


def conditional(*names):
    return "## Conditional reading\n\n" + "".join(
        f"- If the task changes forms, read [guide]({name}).\n" for name in names
    )


class GraphTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve()
        self.cache = self.root / "state" / "success.json"

    def put(self, path, body):
        file = self.root / path
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_text(body, encoding="utf-8")
        return file

    def test_shared_subgraph_and_ordinary_links(self):
        """Converging roles share a guide. Examples and task links add no edges."""
        self.put("AGENTS.md", conditional("design/ui.md", "server.md"))
        self.put("design/ui.md", required("../padrões.md"))
        self.put("server.md", conditional("./padrões.md"))
        self.put("padrões.md", "[Example](missing.md)\n```md\n" + required("AGENTS.md") + "```\n")
        self.assertTrue(graph.validate(self.root))

    def test_inline_code_before_reading_section(self):
        """A backtick in the info string rules out a fence opener."""
        for line in ("```example```", "````example```` and more", "    ~~~", "\t```"):
            self.put("AGENTS.md", line + "\n" + required("missing.md"))
            with self.subTest(line=line), self.assertRaisesRegex(
                graph.GraphError, r"AGENTS.md:4: missing.md"
            ):
                graph.validate(self.root)

    def test_container_fences(self):
        """A list or quote can contain examples without hiding the next real edge."""
        self.put("leaf.md", "Leaf")
        for prefix, continuation, marker in (
            ("- ", "  ", "```"),
            ("1. ", "   ", "~~~"),
            ("> ", "> ", "```"),
            ("> - ", ">   ", "~~~"),
        ):
            example = (
                prefix + marker + "md\n"
                + continuation + "## Mandatory reading\n"
                + continuation + "- Read [example](AGENTS.md).\n"
                + continuation + marker + "\n\n"
            )
            with self.subTest(prefix=prefix):
                self.put("AGENTS.md", example + required("leaf.md"))
                self.assertTrue(graph.validate(self.root))
                self.put("AGENTS.md", example + required("missing.md"))
                with self.assertRaisesRegex(graph.GraphError, "AGENTS.md:8: missing.md"):
                    graph.validate(self.root)

    def test_section_after_list_or_quote(self):
        """The real section starts outside the container, even without an explicit end."""
        for example in ("- ```md\n  example\n  ```\n\n", "- ```md\n  example\n", "> ~~~md\n> example\n"):
            self.put("AGENTS.md", example + required("missing.md"))
            with self.subTest(example=example), self.assertRaisesRegex(graph.GraphError, "missing.md"):
                graph.validate(self.root)

    def test_fences_on_list_continuation_lines(self):
        """Fences can start below a list marker and close with different indentation."""
        before = "- A list item\n\n  ```md\n  example\n    ```\n\n"
        after = "\n## Notes\n\n- Another item\n\n    ```md\n    another example\n  ```\n"
        self.put("AGENTS.md", before + "## Mandatory reading\n\n- Read [guide](missing.md).\n" + after)
        with self.assertRaisesRegex(graph.GraphError, "AGENTS.md:9: missing.md"):
            graph.validate(self.root, cache=self.cache)
        self.put("AGENTS.md", "- Item\n\n    ```md\n    ## Mandatory reading\n"
                              "    - Read [example](AGENTS.md).\n  ```\n")
        self.assertTrue(graph.validate(self.root, cache=self.cache))
        self.assertFalse(graph.validate(self.root, cache=self.cache))

    def test_fences_after_empty_markers(self):
        for marker in ("-", "+  ", "*", "1.", "10)", "-     code\n", "12.     code\n",
                       "- First\nlazy line\n"):
            indent = " " * (len(marker.split()[0]) + 1)
            before = f"{marker}\n{indent}```md\n{indent}example\n{indent}  ```\n"
            after = f"\n## Notes\n\n{marker}\n{indent}  ```md\n{indent}example\n{indent}```\n"
            self.put("AGENTS.md", before + "\n## Mandatory reading\n\n- Read [guide](missing.md).\n" + after)
            number = 8 + marker.count("\n")
            with self.subTest(marker=marker), self.assertRaisesRegex(graph.GraphError, f"AGENTS.md:{number}: missing.md"):
                graph.validate(self.root, cache=self.cache)

    def test_unmatched_fence_cannot_swallow_a_section(self):
        self.put("AGENTS.md", "```md\nexample\n" + required("missing.md"))
        with self.assertRaisesRegex(graph.GraphError, "AGENTS.md:1: .*fence"):
            graph.validate(self.root)

    def test_nonparagraph_list_item_does_not_capture_top_level_fence(self):
        for item in ("-", "- # Header", "-     code", "- ---", "- * * *", "- > ## Header"):
            self.put("AGENTS.md", item + "\nOutside paragraph\n\n  ```md\nexample\n  ```\n\n"
                     "## Mandatory reading\n\n- Read [guide](missing.md).\n\n"
                     "## Notes\n\n```md\nanother\n```\n")
            with self.subTest(item=item), self.assertRaisesRegex(graph.GraphError, "AGENTS.md:10: missing.md"):
                graph.validate(self.root)

    def test_cycle_trace(self):
        """Even an inactive edge blocks execution with every edge in cycle order."""
        self.put("AGENTS.md", conditional("guides/A.md"))
        self.put("guides/A.md", "\n" * 5 + required("B.md"))
        self.put("guides/B.md", "\n" * 9 + required("C.md"))
        self.put("guides/C.md", "\n" * 2 + conditional("../guides/A.md"))
        with self.assertRaises(graph.GraphError) as error:
            graph.validate(self.root)
        message = str(error.exception)
        self.assertLess(message.index("A.md:8"), message.index("B.md:12"))
        self.assertLess(message.index("B.md:12"), message.index("C.md:5"))
        self.assertIn("../guides/A.md", message)
        self.assertIn("guides/A.md", message[message.index("C.md:5"):])

    def test_self_and_back_to_root(self):
        """Path aliases cannot hide a one-node cycle or a back edge to the root."""
        self.put("AGENTS.md", required("guide.md"))
        for target in ("./guide.md", "AGENTS.md"):
            self.put("guide.md", required(target))
            with self.subTest(target=target), self.assertRaisesRegex(graph.GraphError, "guide.md:3"):
                graph.validate(self.root)

    def test_invalid_declarations(self):
        """Missing conditions, broken syntax and unclassified instructions must block."""
        for declaration in (
            "## Conditional reading\n- If , read [x](guide.md).",
            "## Conditional reading\n- Read [x](guide.md).",
            "## Mandatory reading\n- See [x](guide.md).",
            "## Mandatory reading\n- Read [x](guide.md)",
            "## Mandatory reading\n- Read [x](../guide.md).",
            "## Required reading\n- Read [x](guide.md).",
            "## Conditional reading\n- If A, read [x](x.md). If B, read [y](guide.md).",
        ):
            self.put("AGENTS.md", declaration)
            self.put("guide.md", "Leaf")
            with self.subTest(declaration=declaration), self.assertRaisesRegex(
                graph.GraphError, r"AGENTS.md:2"
            ):
                graph.validate(self.root)

    def test_missing_or_unreadable(self):
        """A broken conditional target gives a fixable source, line and resolved path."""
        self.put("AGENTS.md", required("guides/programming.md"))
        self.put("guides/programming.md", conditional("../database.md"))
        for unreadable in (False, True):
            if unreadable:
                (self.root / "database.md").write_bytes(b"\xff")
            with self.assertRaises(graph.GraphError) as error:
                graph.validate(self.root)
            message = str(error.exception)
            self.assertIn("guides/programming.md:3", message)
            self.assertIn("../database.md", message)
            self.assertIn(str(self.root / "database.md"), message)

    def test_cache_only_covers_current_structure(self):
        """Unreadable or incomplete caches, changed contents and lost files invalidate success."""
        root = self.put("AGENTS.md", required("guide.md"))
        guide = self.put("guide.md", "valid")
        self.assertTrue(graph.validate(self.root, cache=self.cache))
        self.assertFalse(graph.validate(self.root, cache=self.cache))
        self.assertTrue(graph.validate(self.root, cache=self.cache, force=True))
        for invalid in (b"\xff", b"{", json.dumps({"paths": []}).encode()):
            self.cache.write_bytes(invalid)
            self.assertTrue(graph.validate(self.root, cache=self.cache))
        self.put("guide.md", required("child.md"))
        with self.assertRaisesRegex(graph.GraphError, "child.md"):
            graph.validate(self.root, cache=self.cache)
        self.put("child.md", "leaf")
        self.assertTrue(graph.validate(self.root, cache=self.cache))
        guide.rename(self.root / "gone.md")
        with self.assertRaisesRegex(graph.GraphError, "guide.md"):
            graph.validate(self.root, cache=self.cache)
        root.unlink()
        with self.assertRaises(graph.GraphError) as error:
            graph.validate(self.root, cache=self.cache)
        self.assertIn(str(root), str(error.exception))

    def test_equal_size_equal_time_edit(self):
        """A stale success cannot authorize a modified graph with preserved timestamps."""
        root = self.put("AGENTS.md", required("a.md"))
        self.put("a.md", "leaf")
        graph.validate(self.root, cache=self.cache)
        metadata = root.stat()
        self.put("AGENTS.md", required("b.md"))
        os.utime(root, ns=(metadata.st_atime_ns, metadata.st_mtime_ns))
        with self.assertRaisesRegex(graph.GraphError, "b.md"):
            graph.validate(self.root, cache=self.cache)

    def test_recheck_after_access_failure(self):
        """A temporary read failure invalidates the old success, even on unchanged bytes."""
        root = self.put("AGENTS.md", "No edges")
        graph.validate(self.root, cache=self.cache)
        with patch.object(Path, "read_bytes", side_effect=PermissionError("no access")):
            with self.assertRaises(graph.GraphError) as exc:
                graph.validate(self.root, cache=self.cache)
            self.assertIn(str(root), str(exc.exception))
        self.assertTrue(graph.validate(self.root, cache=self.cache))

    def test_mutation_during_validation(self):
        """An edit after a file is read forces a new check before returning success."""
        root = self.put("AGENTS.md", required("guide.md"))
        self.put("guide.md", "leaf")
        original = Path.read_bytes

        def change_while_reading(path):
            body = original(path)
            if path == root and b"guide.md" in body:
                self.put("AGENTS.md", required("missing.md"))
            return body

        with patch.object(Path, "read_bytes", change_while_reading):
            with self.assertRaisesRegex(graph.GraphError, "missing.md"):
                graph.validate(self.root, cache=self.cache)

    def test_mutation_during_snapshot_recheck(self):
        """An edit while rechecking another file invalidates full and cached passes."""
        original = Path.read_bytes
        for cached in (False, True):
            for trigger, changed in (("guide.md", "AGENTS.md"), ("AGENTS.md", "guide.md")):
                with self.subTest(cached=cached, changed=changed):
                    self.put("AGENTS.md", required("guide.md"))
                    self.put("guide.md", "leaf")
                    if cached:
                        graph.validate(self.root, cache=self.cache)
                    reads = 0

                    def edit_on_second_read(path):
                        nonlocal reads
                        data = original(path)
                        if path == self.root / trigger:
                            reads += 1
                            if reads == 2:
                                self.put(changed, required("missing.md"))
                        return data

                    with patch.object(Path, "read_bytes", edit_on_second_read):
                        with self.assertRaisesRegex(graph.GraphError, "missing.md"):
                            graph.validate(self.root, cache=self.cache, force=not cached)
                    self.assertFalse(self.cache.exists())

    def test_mutation_while_saving_cache(self):
        """Saving a result cannot let a concurrent guide edit bypass validation."""
        self.put("AGENTS.md", required("guide.md"))
        self.put("guide.md", "leaf")
        write = graph.write

        def edit_before_return(path, text):
            write(path, text)
            self.put("guide.md", required("missing.md"))

        with patch.object(graph, "write", edit_before_return):
            with self.assertRaisesRegex(graph.GraphError, "missing.md"):
                graph.validate(self.root, cache=self.cache)
        self.assertFalse(self.cache.exists())

    def test_equal_stamp_mutation_during_recheck(self):
        """Windows may preserve all stat fields when another file is being verified."""
        root = self.put("AGENTS.md", required("child.md"))
        self.put("good.md", "Leaf")
        original = Path.read_bytes
        for cached in (False, True):
            child = self.put("child.md", required("good.md"))
            if cached:
                graph.validate(self.root, cache=self.cache)
            reads = 0

            def change(path):
                nonlocal reads
                data = original(path)
                if path == root:
                    reads += 1
                    if reads == 2:
                        stamp = child.stat()
                        self.put("child.md", required("gone.md"))
                        os.utime(child, ns=(stamp.st_atime_ns, stamp.st_mtime_ns))
                return data

            with self.subTest(cached=cached), patch.object(Path, "read_bytes", change):
                with self.assertRaisesRegex(graph.GraphError, "gone.md"):
                    graph.validate(self.root, cache=self.cache, force=not cached)

    def test_equal_stamp_root_edit_during_final_guide_read(self):
        """Changing an already verified root must invalidate both kinds of pass."""
        original = Path.read_bytes
        guide = self.put("good.md", "Leaf")
        for cached in (False, True):
            root = self.put("AGENTS.md", required("good.md"))
            if cached:
                graph.validate(self.root, cache=self.cache)
            root_reads = 0

            def change(path):
                nonlocal root_reads
                data = original(path)
                if path == root:
                    root_reads += 1
                elif path == guide and root_reads >= 2:
                    stamp = root.stat()
                    self.put("AGENTS.md", required("gone.md"))
                    os.utime(root, ns=(stamp.st_atime_ns, stamp.st_mtime_ns))
                return data

            with self.subTest(cached=cached), patch.object(Path, "read_bytes", change):
                with self.assertRaisesRegex(graph.GraphError, "gone.md"):
                    graph.validate(self.root, cache=self.cache if cached else None)

    def test_pinned_graph(self):
        """A product must use its committed index and transitive guides, even on a cache hit."""
        def git(*args):
            return subprocess.check_output(
                ["git", "-c", "user.name=Test", "-c", "user.email=test@example.invalid",
                 "-c", "commit.gpgSign=false", *args], cwd=self.root, text=True
            ).strip()

        git("init", "-q")
        self.put("AGENTS.md", required("stdlib/index.md"))
        self.put("stdlib/index.md", required("math.md"))
        self.put("stdlib/math.md", "first version")
        git("add", "stdlib")
        git("commit", "-qm", "first")
        first = git("rev-parse", "HEAD")
        git("tag", "-a", "-m", "not a commit", "tagged")
        tag = git("rev-parse", "tagged")
        self.put("stdlib/math.md", conditional("index.md"))
        git("commit", "-qam", "second")
        second = git("rev-parse", "HEAD")
        self.assertTrue(graph.validate(self.root, first, self.cache))
        self.assertEqual(graph.read(self.root, "stdlib/math.md", first), "first version")
        self.assertFalse(graph.validate(self.root, first, self.cache))
        for version in (second, None, "HEAD", "f" * 40, tag):
            with self.subTest(version=version), self.assertRaises(graph.GraphError):
                graph.validate(self.root, version, self.cache)

    def test_role_routes(self):
        """A valid generic graph cannot bypass required routes or mandatory discovery."""
        roles = ("planning", "programming", "review", "stdlib", "documentation")
        self.put("AGENTS.md", conditional(*(f"guides/{name}.md" for name in roles)))
        for name in roles:
            self.put(f"guides/{name}.md", required("../stdlib/index.md"))
        self.put("stdlib/index.md", "No functions")
        graph.validate(self.root, production=True)
        self.put("guides/review.md", conditional("../stdlib/index.md"))
        graph.validate(self.root, cache=self.cache)
        with self.assertRaisesRegex(graph.GraphError, "review.md"):
            graph.validate(self.root, cache=self.cache, production=True)
        self.put("AGENTS.md", conditional("guides/documentation.md"))
        with self.assertRaisesRegex(graph.GraphError, "planning.md"):
            graph.validate(self.root, production=True)

    def test_linked_root_must_still_have_the_role_index(self):
        """A canonical alias for the root cannot silently remove all role checks."""
        destination = self.put("other.md", "No edges")
        resolve = Path.resolve

        # Simulate link resolution also on Windows hosts without symlink rights.
        def alias(path):
            return destination if path == self.root / "AGENTS.md" else resolve(path)

        with patch.object(Path, "resolve", alias):
            with self.assertRaisesRegex(graph.GraphError, "AGENTS.md"):
                graph.validate(self.root, production=True)
