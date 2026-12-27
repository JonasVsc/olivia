"""Workflow contract tests with disposable Git repositories and fresh session tickets."""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from olivia.storage import write
from olivia.workflow import Project, WorkflowError

ROOT = Path(__file__).resolve().parents[1]


def git(repo, *args):
    return subprocess.check_output(["git", "-C", repo, *args], text=True).strip()


def result(outcome="ready", **values):
    return {"outcome": outcome, "report": "Findings for " + outcome, **values}


class CheckpointTests(unittest.TestCase):
    def test_atomic_write_near_path_limit(self):
        """A valid backup path must leave room for its temporary sibling."""
        with tempfile.TemporaryDirectory() as directory:
            # Exercise the Windows path limit or the POSIX filename limit.
            size = 250 - len(directory) if os.name == "nt" else 240
            target = Path(directory) / ("a" * size)
            target.write_bytes(b"original")
            with patch("olivia.storage.os.fsync", side_effect=OSError("interrupted")):
                with self.assertRaisesRegex(OSError, "interrupted"):
                    write(target, "partial")
            self.assertEqual(target.read_bytes(), b"original")
            write(target, "updated")
            self.assertEqual(target.read_bytes(), b"updated")
            self.assertEqual(list(target.parent.iterdir()), [target])


class WorkflowTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.base = Path(tmp.name).resolve()
        self.product = self.base / "new product"
        self.root = self.base / "custom factory"
        for repo in self.product, self.root:
            repo.mkdir()
            git(repo, "init", "-q", "-b", "main")
            git(repo, "config", "user.email", "local@example.test")
            git(repo, "config", "user.name", "Test")
        shutil.copy(ROOT / "AGENTS.md", self.root)
        for folder in "guides", "stdlib":
            shutil.copytree(ROOT / folder, self.root / folder)
        self.project = Project.setup(self.product, self.root)

    def start(self, prompt="Build the importer"):
        self.task = self.project.start(prompt)
        return self.task

    def send(self, stage, outcome="ready", **values):
        request = self.task.dispatch()
        self.assertEqual(request["startup"]["stage"], stage)
        if outcome == "passed":
            values.setdefault("tests", "unit tests passed")
        self.task.finish(request["session"], result(outcome, **values))
        return request

    def planned(self):
        self.start()
        self.send("plan")
        self.task.decide("approve")

    def assessed(self):
        self.planned()
        self.send("implement", "passed")
        self.send("review", "approved")

    def reject(self, issue):
        self.send("implement", "passed")
        self.send("review", "rejected", issues=[issue, issue])

    def test_isolated_versions(self):
        """CA-01–03, 37–40, 52–54. Revisions carry only the latest relevant inputs."""
        self.start()
        other = self.project.start("Unrelated work")
        self.assertNotEqual(other.directory, self.task.directory)
        first = self.send("plan")
        self.assertEqual(first["input"], "Build the importer")
        self.assertEqual(first["startup"]["olivia"], str(self.root))
        with self.assertRaises(WorkflowError):
            self.task.dispatch()
        self.task.decide("changes")
        self.assertEqual(self.task.state["mode"], "feedback")
        with self.assertRaises(WorkflowError):
            self.task.decide("approve")
        for i in range(2):
            self.task.decide("feedback" if i == 0 else "changes", f"Feedback {i}")
            paths = self.send("plan")["input"]
            self.assertEqual(len(paths), 3)
            self.assertEqual(Path(paths[0]).read_text(), "Build the importer")
            self.assertIn(f"Feedback {i}", Path(paths[2]).read_text())
        self.task.decide("approve")
        initial = self.send("implement", "passed")
        self.assertEqual(len(initial["input"]), 1)
        self.assertNotIn(initial["input"][0], paths)
        review = self.send("review", "rejected", issues=["zero"])
        self.assertEqual(review["input"][0], initial["input"][0])
        correction = self.send("implement", "passed")
        self.assertEqual(len(correction["input"]), 2)
        self.assertNotEqual(initial["session"], correction["session"])
        again = self.send("review", "approved")
        self.assertEqual(again["input"][0], initial["input"][0])
        self.send("assess", "none")
        self.send("document")
        self.task.decide("changes", "Explain zero")
        self.send("document")
        self.assertEqual(self.task.state["mode"], "decision")
        self.assertEqual(git(self.product, "rev-list", "--all"), "")

    def test_counter_controls(self):
        """CA-61–75. One grant survives interruption and a broken guide, then expires."""
        self.planned()
        for _ in range(3):
            self.reject("bounds")
        state = self.task.state
        self.assertEqual(state["mode"], "limit")
        self.assertEqual(state["counters"]["review"]["issues"], {"bounds": 3})
        self.task.decide("continue")
        guide = self.root / "guides/review.md"
        original = guide.read_bytes()
        guide.unlink()
        with self.assertRaises(ValueError):
            self.task.dispatch()
        self.assertTrue(state["extra"])
        self.assertIn("review.md", (self.task.directory / "status.md").read_text(encoding="utf-8"))
        guide.write_bytes(original)
        self.task = Project.open(self.product).load(self.task.directory.name)
        self.assertEqual(self.task.state["mode"], "held")
        self.task.confirm()
        self.reject("other")
        self.assertEqual(self.task.state["mode"], "limit")
        self.task.decide("instruct", "Inspect the boundary")
        self.assertEqual(self.task.state["counters"]["review"]["rejections"], 0)
        for i in range(5):
            self.reject(str(i))
        self.task.decide("replan", "Restrict scope")
        self.send("plan")
        self.assertEqual(self.task.state["counters"]["review"]["rejections"], 5)
        self.task.decide("approve")
        self.assertEqual(self.task.state["counters"]["review"]["rejections"], 0)
        self.task.decide("cancel")
        self.assertEqual(self.task.state["mode"], "cancelled")
        self.assertGreaterEqual(len(list(self.task.directory.glob("*review*.md"))), 9)

    def test_interrupt_and_scope(self):
        """CA-33, 67–69. Incomplete work resumes with fresh authority and unchanged input."""
        self.planned()
        first = self.task.dispatch()
        self.task.hold()
        self.task.confirm()
        second = self.task.dispatch()
        self.assertNotEqual(first["session"], second["session"])
        self.assertEqual(first["input"], second["input"])
        with self.assertRaises(WorkflowError):
            self.task.finish(first["session"], result("passed", tests="ok"))
        self.task.finish(second["session"], result("scope", target="product"))
        self.assertEqual(len(self.send("plan")["input"]), 3)
        self.task.hold()
        self.task.confirm()
        self.assertEqual(self.task.state["mode"], "decision")
        self.task.decide("cancel")
        self.assertEqual(git(self.product, "rev-list", "--all"), "")

    def test_limit_configuration(self):
        """CA-63–64. A configuration can trigger both limits in one pause."""
        (self.product / ".olivia").mkdir(exist_ok=True)
        (self.product / ".olivia/limits.md").write_text("Stage limit: 2\nIssue limit: 2\n")
        self.planned()
        self.reject("bounds")
        self.reject("bounds")
        self.assertEqual(len(self.task.state["triggers"]), 2)
        self.task.hold()
        self.task.confirm()
        self.assertEqual(self.task.state["mode"], "limit")
        self.task.decide("cancel")
        with self.assertRaises(WorkflowError):
            self.task.dispatch()

    def test_blocked_first_prompt(self):
        """CA-100. A missing root must retain the exact prompt without launching."""
        (self.root / "AGENTS.md").unlink()
        self.start("a\nb")
        self.assertEqual(self.task.state["mode"], "held")
        shutil.copy(ROOT / "AGENTS.md", self.root)
        self.task.confirm()
        self.assertEqual(self.send("plan")["input"], "a\nb")

    def test_record_is_off_limits_without_approval(self):
        """CA-85. A successful test run cannot authorize an undocumented adoption."""
        self.planned()
        request = self.task.dispatch()
        record = self.product / ".olivia/stdlib.md"
        record.write_text("unapproved")
        with self.assertRaisesRegex(WorkflowError, "integration"):
            self.task.finish(request["session"], result("passed", tests="passed"))
        self.assertEqual(self.task.state["mode"], "held")

    def test_same_revision_remains_during_scope_change(self):
        """CA-60, 88. Product replanning cannot silently cancel an approved extraction."""
        self.assessed()
        self.send("assess", "proposal", files=["stdlib/example.c"], replaces="example",
                  dependencies="none", impact="Same observable behavior")
        self.task.decide("approve")
        self.send("library", "scope", target="product")
        self.send("plan")
        self.task.decide("approve")
        self.assertTrue(self.task.state["changed"])
        self.assertEqual(self.task.state["stage"], "library")
        self.assertFalse((self.product / "vendor").exists())

    def test_stage_only_override_and_retry_resolution(self):
        """CA-62–63. A fixed issue ends its streak while unrelated failures remain independent."""
        (self.product / ".olivia").mkdir()
        (self.product / ".olivia/limits.md").write_text("Stage limit: 2\n")
        self.planned()
        self.assertEqual(self.task.state["limits"]["Issue"], 3)
        self.reject("first")
        self.reject("second")
        self.assertEqual(self.task.state["mode"], "limit")
        self.assertEqual(self.task.state["counters"]["review"]["issues"], {"second": 1})
        self.task.decide("continue")
        self.send("implement", "passed")
        self.send("review", "approved")
        self.assertEqual(self.task.state["counters"]["review"]["rejections"], 0)
        self.assertFalse(self.task.state["extra"])

    def test_rejected_tests_and_repeated_documentation(self):
        """CA-04, 09. Failed tests block technical approval. Only accepted documents can publish."""
        self.planned()
        self.send("implement", "failed", tests="1 failure", issues=["boundary"])
        self.assertEqual(self.task.state["stage"], "implement")
        self.send("implement", "passed")
        self.send("review", "approved")
        self.send("assess", "none")
        documents = []
        for version in range(3):
            request = self.send("document")
            if version:
                self.assertIn(str(self.task.directory / documents[-1]), request["input"])
            documents.append(self.task.state["artifacts"]["document"])
            if version < 2:
                self.task.decide("changes", "Explain the result")
        self.assertEqual(len(set(documents)), 3)
        self.assertFalse(git(self.product, "rev-list", "--all"))
        self.task.decide("approve")
        self.assertEqual(self.task.state["stage"], "publish")

    def test_setup_rejects_bad_graph(self):
        """CA-89. Failed first setup must leave no local configuration."""
        new = self.base / "separate"
        new.mkdir()
        git(new, "init", "-q")
        guide = self.root / "guides/review.md"
        guide.write_text("## Mandatory reading\n- Read [Review](review.md).\n")
        with self.assertRaisesRegex(ValueError, "review.md:2"):
            Project.setup(new, self.root)
        with self.assertRaisesRegex(WorkflowError, "setup"):
            Project.open(new)

    def test_specialist_cannot_modify_library(self):
        """CA-13. An assessment must leave the reviewed work and library alone."""
        self.assessed()
        call = self.task.dispatch()
        (self.root / "stdlib/unapproved.c").write_text("int new_work;")
        with self.assertRaisesRegex(WorkflowError, "library"):
            self.task.finish(call["session"], result("none"))
        self.task = self.project.load(self.task.directory.name)
        self.task.confirm()
        with self.assertRaisesRegex(WorkflowError, "library"):
            self.task.dispatch()
        (self.root / "stdlib/unapproved.c").unlink()
        self.task.confirm()
        self.send("assess", "none")
        self.assertEqual(self.task.state["stage"], "document")

    def test_drift_and_false_results(self):
        """A stale review cannot approve a different implementation or missing test run."""
        self.planned()
        call = self.task.dispatch()
        with self.assertRaises(WorkflowError):
            self.task.finish(call["session"], result("passed"))
        self.task.finish(call["session"], result("passed", tests="unit suite passed"))
        (self.product / "extra.c").write_text("int change;")
        with self.assertRaises(WorkflowError):
            self.task.dispatch()
        self.assertEqual(self.task.state["mode"], "held")
