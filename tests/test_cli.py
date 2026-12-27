"""Exercise the same JSON exchange used by a Codex coordinator."""

import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

from olivia.workflow import Project
from tests.test_workflow import ROOT, git


class CommandTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.product = Path(self.tmp.name).resolve()
        git(self.product, "init", "-q")

    def cli(self, *args, body=None, code=0):
        process = subprocess.run([sys.executable, ROOT / "olivia_cli.py", *args],
                                 input=json.dumps(body) if body else None, encoding="utf-8",
                                 capture_output=True, cwd=self.product)
        self.assertEqual(process.returncode, code, process.stderr + process.stdout)
        return json.loads(process.stdout)

    def test_host_session(self):
        """CA-11, 35 and 36. Only setup needs the factory path. A stale session cannot respond."""
        self.cli("setup")
        self.assertIn("olivia.launcher", (self.product / "AGENTS.md").read_text(encoding="utf-8"))
        first = self.cli("start", "Import orders")
        self.assertEqual(first["request"]["input"], "Import orders")
        code = first["id"]
        session = first["request"]["session"]
        output = {"outcome": "ready", "report": "Preserve zero"}
        plan = self.cli("result", code, session, body=output)
        self.assertIn("Preserve zero", plan["present"])
        self.assertEqual(plan["mode"], "decision")
        self.cli("result", code, session, body=output, code=1)
        self.cli("resume", code)
        self.assertEqual(self.cli("confirm", code)["mode"], "decision")
        request = self.cli("decide", code, "approve")["request"]
        self.assertEqual(request["startup"]["role"], "programmer")
        self.assertEqual(len(request["input"]), 1)

    def test_fresh_adapter(self):
        """A configured executable runs once per stage and stops at each decision."""
        runner = self.product / "fixture.py"
        runner.write_text("""import json, sys
r = json.load(sys.stdin)
assert set(r) == {'startup','input'}
stage = r['startup']['stage']
outcome = {'implement':'passed','review':'approved','assess':'none'}.get(stage,'ready')
print(json.dumps(dict(outcome=outcome, report=stage, tests='unit suite passed')))
""")
        self.cli("setup", "--runner", str(runner))
        start = self.cli("start", "Import")
        self.assertEqual(start["mode"], "decision")
        docs = self.cli("decide", start["id"], "approve")
        self.assertEqual((docs["stage"], docs["mode"]), ("document", "decision"))
        self.assertFalse(git(self.product, "rev-list", "--all"))

    def test_resume_records_graph_error(self):
        """A failed recheck persists the graph blocker until confirmed recovery."""
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            git(root, "init", "-q")
            shutil.copy(ROOT / "AGENTS.md", root)
            for folder in ("guides", "stdlib"):
                shutil.copytree(ROOT / folder, root / folder)
            Project.setup(self.product, root)
            start = self.cli("start", "Import")
            code = start["id"]
            (root / "guides/review.md").unlink()
            blocked = self.cli("resume", code, code=1)
            self.assertIn("review.md", blocked["error"])
            self.assertEqual(blocked["blocker"], blocked["error"])
            saved = self.cli("status", code)
            self.assertEqual(saved["blocker"], blocked["error"])
            status = Path(start["directory"]) / "status.md"
            self.assertIn(blocked["error"], status.read_text(encoding="utf-8"))
            shutil.copy(ROOT / "guides/review.md", root / "guides")
            self.assertEqual(self.cli("resume", code)["mode"], "held")
            self.assertEqual(self.cli("confirm", code)["request"]["input"], "Import")

    def test_existing_product_setup(self):
        """Installing twice preserves project instructions and supplies a single host route."""
        path = self.product / "AGENTS.md"
        path.write_text("# Existing project\n", encoding="utf-8")
        self.cli("setup")
        self.cli("setup")
        body = path.read_text(encoding="utf-8")
        self.assertTrue(body.startswith("# Existing project\n"))
        self.assertEqual(body.count("olivia.launcher"), 1)
        self.assertEqual(git(self.product, "config", "--local", "olivia.python"), sys.executable)

    def test_failed_adapter(self):
        """An unavailable agent holds the same action with no completed attempt."""
        runner = self.product / "bad.py"
        runner.write_text("raise SystemExit(2)")
        self.cli("setup", "--runner", str(runner))
        response = self.cli("start", "Import", code=1)
        self.assertEqual(response["mode"], "held")
        self.assertEqual(response["counters"], {})
        self.assertIn("plan", response["pending"])
