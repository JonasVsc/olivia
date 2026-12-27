"""Exercise both kinds of adoption through the workflow against disposable Git remotes."""

import unittest
from unittest.mock import patch

from olivia import library, publication
from olivia.storage import load_status
from olivia.workflow import Project, WorkflowError
from tests import test_workflow as flow
from tests.test_publication import connect, git, isolate_git, put


FILES = ["stdlib/quantity.c", "stdlib/quantity.h"]
HEADER = """#ifndef QUANTITY_H
#define QUANTITY_H
[[nodiscard]] bool valid_quantity(int value);
#endif
"""
CALL = '#include "vendor/olivia/quantity.h"\nbool accept(int n) { return valid_quantity(n); }\n'


def implementation(condition):
    return '#include "quantity.h"\nbool valid_quantity(int value) { return ' + condition + '; }\n'


class DeliveryTests(unittest.TestCase):
    start = flow.WorkflowTests.start
    send = flow.WorkflowTests.send

    def setUp(self):
        isolate_git(self)
        flow.WorkflowTests.setUp(self)
        self.factory_remote = self.base / "factory.git"
        self.product_remote = self.base / "product.git"
        for repo, remote in ((self.root, self.factory_remote), (self.product, self.product_remote)):
            git(self.base, "init", "--bare", "-b", "main", str(remote))
            connect(repo, remote)
        self.source = self.root / FILES[0]
        self.copy = self.product / "vendor/olivia/quantity.c"
        self.record = self.product / library.RECORD

    def release(self):
        git(self.root, "add", "stdlib", "guides", "AGENTS.md")
        git(self.root, "commit", "-m", "Fixture revision")
        git(self.root, "push", "origin", "main")
        return git(self.root, "rev-parse", "HEAD")

    def add_function(self, condition):
        put(self.root / FILES[1], HEADER)
        put(self.source, implementation(condition))
        put(self.root / "stdlib/index.md", "# Library\n\nUse valid_quantity to check quantities.\n")

    def work(self, stage, path, content):
        invocation = self.task.dispatch()
        self.assertEqual(invocation["startup"]["stage"], stage)
        put(path, content)
        self.assertEqual(path.read_text(encoding="utf-8"), content)
        self.task.finish(invocation["session"], flow.result("passed", tests="Source check passed"))
        return invocation

    def document_and_deliver(self):
        document = self.task.dispatch()
        self.assertEqual(document["startup"]["stage"], "document")
        put(self.product / "README.md", "The importer accepts zero and positive quantities.\n")
        self.task.finish(document["session"], flow.result("ready"))
        self.assertEqual(git(self.product, "rev-list", "--all"), "")
        self.assertEqual(git(self.root, "rev-parse", "HEAD"), self.base_revision)
        with self.assertRaises(WorkflowError):
            self.task.dispatch()
        self.task.decide("approve")
        publication = self.send("publish", "publish")
        self.assertEqual(publication["startup"]["role"], "documentation")
        restored = Project.open(self.product).load(self.task.directory.name)
        self.assertEqual(restored.state["mode"], "complete")
        journal = restored.state["journal"]
        self.assertEqual(journal["product"]["push"], "confirmed")
        self.assertEqual(journal["product"]["commit"], git(self.product_remote, "rev-parse", "HEAD"))
        self.assertEqual(git(self.product_remote, "rev-list", "--count", "HEAD"), "1")
        remote_files = set(git(self.product_remote, "ls-tree", "-r", "--name-only", "HEAD").splitlines())
        records = {p.relative_to(self.product).as_posix() for p in self.task.directory.glob("*.md")}
        self.assertEqual(records, {f for f in remote_files if f.startswith(".olivia/tasks/")})
        self.assertEqual(git(self.product_remote, "show", "HEAD:import.c"), CALL.strip())
        self.assertEqual(git(self.product_remote, "show", "HEAD:vendor/olivia/quantity.c"),
                         implementation("value >= 0").strip())
        self.assertEqual(git(self.product_remote, "show", "HEAD:" + library.RECORD),
                         self.record.read_text(encoding="utf-8").strip())
        self.assertIn(self.task.directory.name, self.record.read_text(encoding="utf-8"))
        return journal

    def begin_extraction(self):
        self.release()
        self.start()
        self.send("plan")
        self.task.decide("approve")
        self.work("implement", self.product / "import.c", "bool accept(int n) { return n >= 0; }\n")
        self.send("review", "approved")
        self.send("assess", "proposal", files=FILES, replaces="accept in import.c",
                  dependencies="quantity.h", impact="Preserve zero")
        self.task.decide("approve")
        request = self.task.dispatch()
        self.add_function("value >= 0")
        return request["session"]

    def approve_extraction(self):
        session = self.begin_extraction()
        self.task.finish(session, flow.result("passed", tests="C23 passed"))
        self.send("library-review", "approved")

    def prepare_publication(self, adoption=None):
        self.start()
        self.send("plan", **({"adoption": adoption} if adoption else {}))
        self.task.decide("approve")
        self.send("implement", "passed")
        self.send("review", "approved")
        self.send("assess", "none")
        self.send("document")
        self.task.decide("approve")

    def test_withdraw_adoption(self):
        """LIB-REPLAN. Withdraw an update and recover the exact previous selection and task."""
        self.add_function("value >= 0")
        original = self.release()
        library.integrate(self.root, self.product, "previous", original, FILES)
        before = self.record.read_bytes(), self.copy.read_bytes()
        self.add_function("value > 0")
        update = self.release()
        self.start()
        self.send("plan", adoption={"revision": update, "files": FILES})
        self.task.decide("approve")
        self.send("implement", "scope", target="product")
        self.send("plan", report="Keep the previous version")
        original_write = library._write

        def interrupt_record(path, data):
            if path == self.record:
                raise OSError("interrupted rollback")
            original_write(path, data)

        with patch.object(library, "_write", interrupt_record), self.assertRaisesRegex(
                library.LibraryError, "interrupted rollback"):
            self.task.decide("approve")
        self.task = self.project.load(self.task.directory.name)
        self.task.hold()
        self.task.confirm()
        self.task.decide("approve")
        request = self.send("implement", "passed")
        self.assertEqual(request["startup"]["revision"], original)
        self.assertIsNone(self.task.state["selection"])
        self.assertEqual((self.record.read_bytes(), self.copy.read_bytes()), before)

    def test_offline_cancel_and_local_edit(self):
        self.add_function("value >= 0")
        previous = self.release()
        library.integrate(self.root, self.product, "previous", previous, FILES)
        original = self.copy.read_bytes()
        self.add_function("value > 0")
        revision = self.release()
        self.start()
        self.send("plan", adoption={"revision": revision, "files": FILES})
        self.task.decide("approve")
        put(self.copy, "local edit")
        with self.assertRaisesRegex(WorkflowError, "Managed files"):
            self.task.dispatch()
        self.assertEqual(self.copy.read_text(), "local edit")
        self.copy.write_bytes(original)
        self.task.confirm()
        self.task.dispatch()
        away = self.root.rename(self.base / "unavailable")
        try:
            self.task.decide("cancel")
        finally:
            away.rename(self.root)
        self.assertEqual(self.project.start("New task").state["revision"], previous)

    def test_replan_shared_diagnosis_at_limit(self):
        put(self.product / ".olivia/limits.md", "Stage limit: 1\n")
        self.approve_extraction()
        self.send("integrate", "failed", tests="zero failed", issues=["zero"])
        self.send("integration-review", "rejected", issues=["zero"], target="library")
        self.task.decide("replan", "Change library contract")
        self.assertEqual(self.task.dispatch()["startup"]["stage"], "library-plan")

    def test_cancel_pending_extraction(self):
        """LIB-PENDING. An unrelated delivery must never publish a cancelled extraction."""
        self.approve_extraction()
        for _ in range(3):
            self.send("integrate", "passed")
            self.send("integration-review", "rejected", issues=["argument"], target="product")
        self.assertEqual(self.task.state["mode"], "limit")
        self.task.decide("cancel")
        self.assertFalse(self.record.exists())
        self.assertFalse(self.copy.exists())
        self.prepare_publication()
        self.send("publish", "publish")
        files = git(self.product_remote, "ls-tree", "-r", "--name-only", "HEAD")
        self.assertNotIn("vendor/olivia", files)
        self.assertNotIn(library.RECORD, files)

    def test_reject_invalid_initial_integration(self):
        """LIB-PENDING and LIB-DRIFT. A pending or altered copy is no baseline."""
        self.add_function("value >= 0")
        revision = self.release()
        library.integrate(self.root, self.product, "unpublished", None, FILES)
        with self.assertRaises(library.LibraryError):
            self.project.start("Another task")
        library.integrate(self.root, self.product, "previous", revision, FILES)
        put(self.copy, implementation("true"))
        with self.assertRaises(library.LibraryError):
            self.project.start("Another task")

    def test_interrupted_installation_can_be_cancelled(self):
        self.add_function("value >= 0")
        revision = self.release()
        for point in ("record", "checkpoint"):
            with self.subTest(point=point):
                self.start()
                self.send("plan", adoption={"revision": revision, "files": FILES})
                self.task.decide("approve")
                write = library._write
                save = self.task.save

                def interrupted_write(path, data):
                    if point == "record" and path == self.record:
                        raise OSError("record interrupted")
                    write(path, data)

                def interrupted_save():
                    if point == "checkpoint" and self.record.exists():
                        raise OSError("checkpoint interrupted")
                    save()

                with patch.object(library, "_write", interrupted_write), patch.object(
                        self.task, "save", interrupted_save), self.assertRaisesRegex(
                            library.LibraryError if point == "record" else OSError, "interrupted"):
                    self.task.dispatch()
                self.task = self.project.load(self.task.directory.name)
                self.task.hold()
                self.task.decide("cancel")
                self.assertFalse(self.copy.exists())
                self.assertFalse(self.record.exists())
                self.assertIsNone(library.validate_current(self.root, self.product))

    def test_missing_olivia_with_pinned_product(self):
        self.add_function("value >= 0")
        revision = self.release()
        library.integrate(self.root, self.product, "previous", revision, FILES)
        away = self.root.rename(self.base / "unavailable")
        try:
            self.start("Preserve the request")
            self.assertEqual(self.task.state["mode"], "held")
            self.assertIn(str(self.root / "AGENTS.md"), self.task.state["blocker"])
        finally:
            away.rename(self.root)
        self.task = self.project.load(self.task.directory.name)
        self.task.confirm()
        self.assertEqual(self.send("plan")["input"], "Preserve the request")

    def test_ignored_library_test_blocks_release(self):
        session = self.begin_extraction()
        put(self.root / ".gitignore", "/tests/quantity.c\n")
        put(self.root / "tests/quantity.c", '#include "../stdlib/quantity.h"\n')
        with self.assertRaisesRegex(WorkflowError, "tests/quantity.c"):
            self.task.finish(session, flow.result("passed", tests="C23 passed"))
        self.assertEqual(self.task.state["mode"], "held")

    def test_failed_integration_needs_diagnosis(self):
        """INT-ROUTE. Only a fresh reviewer can classify a failed integration."""
        self.approve_extraction()
        self.send("integrate", "failed", tests="zero failed", issues=["zero"])
        request = self.task.dispatch()
        self.assertEqual(request["startup"]["stage"], "integration-review")
        self.assertIn("zero failed", self.task.file(self.task.state["artifacts"]["integrate"]).read_text())
        with self.assertRaises(WorkflowError):
            self.task.finish(request["session"], flow.result("approved"))
        self.task.finish(request["session"], flow.result("rejected", issues=["zero"], target="library"))
        self.assertEqual(self.task.state["stage"], "library")
        self.assertNotIn("library-review", self.task.state["approvals"])
        self.send("library", "passed")
        self.send("library-review", "approved")
        self.send("integrate", "passed")
        self.send("integration-review", "approved")
        self.assertEqual(self.task.state["stage"], "document")

    def test_ignored_dependency_blocks_release(self):
        """LIB-IGNORED. A source omitted by Git must not reach approval or publication."""
        session = self.begin_extraction()
        put(self.root / ".gitignore", "/stdlib/generated.h\n")
        put(self.root / "stdlib/generated.h", "#define BOUND 0\n")
        put(self.source, '#include "generated.h"\n' + implementation("value >= BOUND"))
        with self.assertRaisesRegex(WorkflowError, "generated.h"):
            self.task.finish(session, flow.result("passed", tests="C23 passed"))
        self.assertEqual(self.task.state["mode"], "held")
        self.assertFalse(self.copy.exists())

    def test_dependency_ignored_after_review(self):
        self.approve_extraction()
        put(self.root / ".gitignore", "/stdlib/generated.h\n")
        put(self.root / "stdlib/generated.h", "#define BOUND 1\n")
        with self.assertRaisesRegex(WorkflowError, "generated.h"):
            self.task.dispatch()
        self.assertFalse(self.copy.exists())

    def test_recover_ignored_vendor(self):
        """PUB-RECOVERY. Forced staging must not change the identity of managed files."""
        self.add_function("value >= 0")
        revision = self.release()
        put(self.product / ".gitignore", "/vendor/\n")
        self.prepare_publication({"revision": revision, "files": FILES})
        lost = publication.PublicationError("Lost acknowledgement")
        with patch.object(publication, "_contains", side_effect=[False, lost]), self.assertRaises(
                publication.PublicationError):
            self.send("publish", "publish")
        remote = git(self.product_remote, "rev-parse", "HEAD")
        self.task = self.project.load(self.task.directory.name)
        self.task.confirm()
        self.send("publish", "publish")
        self.assertEqual(self.task.state["mode"], "complete")
        self.assertEqual(git(self.product_remote, "rev-parse", "HEAD"), remote)

    def test_require_all_records_after_dispatch(self):
        """HIST-MISSING. Removing a rejected draft during publish must prevent the commit."""
        self.start()
        self.send("plan")
        draft = self.task.file(self.task.state["artifacts"]["plan"])
        self.task.decide("changes", "Clarify")
        self.send("plan")
        self.task.decide("approve")
        self.send("implement", "passed")
        self.send("review", "approved")
        self.send("assess", "none")
        self.send("document")
        self.task.decide("approve")
        request = self.task.dispatch()
        draft.unlink()
        with self.assertRaises((WorkflowError, FileNotFoundError)):
            self.task.finish(request["session"], flow.result("publish"))
        self.assertFalse(git(self.product, "rev-list", "--all"))

    def test_precommit_failure_updates_status(self):
        """PUB-STATUS. A failed commit has no frozen product snapshot yet."""
        self.prepare_publication()
        original = publication._git

        def fail_after_staging(repo, *args, **kwargs):
            if "commit" in args:
                raise publication.PublicationError("Commit failed")
            return original(repo, *args, **kwargs)

        with patch.object(publication, "_git", fail_after_staging), self.assertRaises(
                publication.PublicationError):
            self.send("publish", "publish")
        status = load_status(self.task.directory / "status.md")
        self.assertEqual(status["mode"], "held")
        self.assertIn("Commit failed", status["blocker"])
        self.task.confirm()
        self.send("publish", "publish")
        self.assertEqual(self.task.state["mode"], "complete")
        self.assertEqual(len(list(self.task.directory.glob("*-publication.md"))), 2)
        (self.project.meta / (self.task.directory.name + ".json")).unlink()
        self.task = self.project.load(self.task.directory.name)
        self.task.confirm()
        self.send("publish", "publish")
        self.assertEqual(self.task.state["mode"], "complete")
        self.assertEqual(git(self.product_remote, "rev-list", "--count", "HEAD"), "1")

    def test_product_code_changed_during_commit(self):
        source = self.product / "main.c"
        put(source, "int main(void) { return 0; }\n")
        self.prepare_publication()
        original = publication._git

        def change(repo, *args, **kwargs):
            if "commit" not in args:
                return original(repo, *args, **kwargs)
            before = source.read_bytes()
            try:
                put(source, "int main(void) { return 42; }\n")
                return original(repo, *args, **kwargs)
            finally:
                source.write_bytes(before)

        with patch.object(publication, "_git", change), self.assertRaises(publication.PublicationError):
            self.send("publish", "publish")
        self.task = self.project.load(self.task.directory.name)
        self.task.confirm()
        with self.assertRaises(publication.PublicationError):
            self.send("publish", "publish")
        (self.project.meta / (self.task.directory.name + ".json")).unlink()
        self.task = self.project.load(self.task.directory.name)
        self.task.confirm()
        with self.assertRaises(publication.PublicationError):
            self.send("publish", "publish")
        self.assertFalse(git(self.product_remote, "rev-list", "--all"))

    def test_product_only_recovery(self):
        """CA-10, 41, 79. A checkout without the local receipt must never publish twice."""
        self.start()
        self.send("plan")
        self.task.decide("approve")
        self.work("implement", self.product / "program.c", "int main(void) {return 0;}\n")
        self.send("review", "approved")
        self.send("assess", "none")
        self.send("document")
        self.task.decide("approve")
        self.send("publish", "publish")
        before = git(self.product_remote, "rev-parse", "HEAD")
        (self.project.meta / (self.task.directory.name + ".json")).unlink()
        # A fresh Windows checkout may materialize LF task records as CRLF.
        git(self.product, "config", "core.autocrlf", "true")
        for path in self.task.directory.glob("*.md"):
            path.unlink()
        git(self.product, "checkout-index", "--all", "--force")
        self.assertIn(b"\r\n", (self.task.directory / "status.md").read_bytes())
        self.task = self.project.load(self.task.directory.name)
        self.assertEqual(self.task.state["mode"], "held")
        self.task.confirm()
        self.send("publish", "publish")
        self.assertEqual(git(self.product_remote, "rev-parse", "HEAD"), before)
        self.assertEqual(self.task.state["journal"]["product"]["commit"], before)
        self.assertEqual(self.task.state["mode"], "complete")

    def test_adopt_existing(self):
        """CA-16, 46, 81. Approval pins an older release and only the product gets a commit."""
        self.add_function("value >= 0")
        put(self.root / "stdlib/unrelated.c", "int unrelated;\n")
        approved = self.release()
        put(self.source, implementation("value > 0"))
        self.base_revision = self.release()
        self.start()
        self.send("plan", adoption={"revision": approved, "files": FILES})
        self.assertFalse(self.record.exists())
        self.assertFalse(self.copy.exists())
        self.task.decide("approve")
        first = self.work("implement", self.product / "import.c", CALL)
        self.assertEqual(first["startup"]["revision"], approved)
        self.assertEqual(self.copy.read_text(), implementation("value >= 0"))
        self.assertFalse((self.copy.parent / "unrelated.c").exists())
        self.send("review", "approved")
        self.send("assess", "none")
        self.project.start("Unrelated task with private records")
        journal = self.document_and_deliver()
        self.assertEqual(set(journal), {"product"})
        self.assertEqual(library.pinned(self.product), approved)
        self.assertEqual(git(self.factory_remote, "rev-parse", "HEAD"), self.base_revision)
        self.assertEqual(git(self.root, "rev-parse", "HEAD"), self.base_revision)

    def test_graph_interrupts_publication(self):
        """CA-84, 99. Recover the confirmed library hash across a graph fix and a newer release."""
        self.release()
        self.start()
        self.send("plan")
        self.task.decide("approve")
        importer = self.product / "import.c"
        self.work("implement", importer, "bool accept(int n) { return n >= 0; }\n")
        self.send("review", "approved")
        self.send("assess", "proposal", files=FILES, replaces="accept in import.c",
                  dependencies="quantity.h", impact="Preserve zero")
        self.task.decide("approve")
        request = self.task.dispatch()
        self.add_function("value >= 0")
        self.task.finish(request["session"], flow.result("passed", tests="C23 passed"))
        self.send("library-review", "approved")
        self.work("integrate", importer, CALL)
        self.send("integration-review", "approved")
        self.send("document")
        self.task.decide("approve")
        guide = self.root / "guides/testing.md"
        original = guide.read_bytes()
        check = self.task.check

        def break_guide():
            if self.task.state["journal"].get("olivia", {}).get("push") == "confirmed":
                guide.unlink(missing_ok=True)
            check()

        with patch.object(self.task, "check", break_guide), self.assertRaisesRegex(ValueError, "testing.md"):
            self.send("publish", "publish")
        self.assertEqual(self.task.state["mode"], "held")
        self.assertIn("testing.md", (self.task.directory / "status.md").read_text(encoding="utf-8"))
        self.assertFalse(git(self.product, "rev-list", "--all"))
        approved = git(self.factory_remote, "rev-parse", "HEAD")
        guide.write_bytes(original)
        self.add_function("value > 0")
        latest = self.release()
        self.task = self.project.load(self.task.directory.name)
        self.task.confirm()
        self.send("publish", "publish")
        self.assertEqual(library.pinned(self.product), approved)
        self.assertEqual(git(self.factory_remote, "rev-parse", "HEAD"), latest)
        self.assertEqual(self.task.state["mode"], "complete")

    def test_extract_correct_and_deliver(self):
        """CA-05-08, 56-59, 76, 83, 87. Only the final reviewed revision may reach both remotes."""
        self.base_revision = self.release()
        self.start()
        self.send("plan")
        self.task.decide("approve")
        importer = self.product / "import.c"
        self.work("implement", importer, "bool accept(int n) { return n >= 0; }\n")
        self.send("review", "approved")
        proposal = dict(files=FILES, replaces="Replace accept's inline predicate in import.c.",
                        dependencies="quantity.c includes quantity.h.", impact="Preserve zero.")
        self.send("assess", "proposal", **proposal)
        self.task.decide("changes")
        self.assertEqual(self.task.state["mode"], "feedback")
        self.task.decide("feedback", "Include tests for both signs.")
        self.send("library-plan", **proposal)
        self.task.decide("approve")
        first = self.task.dispatch()
        self.assertEqual(first["startup"]["stage"], "library")
        self.add_function("value == 1")
        put(self.root / "tests/quantity.c", '#include "../stdlib/quantity.h"\n'
            'int main(void) { return !valid_quantity(1) || valid_quantity(-1); }\n')
        self.task.finish(first["session"], flow.result("passed", tests="Source check passed"))
        self.send("library-review", "rejected", issues=["positive values above one"])
        self.work("library", self.source, implementation("value > 0"))
        self.assertFalse(self.copy.exists())
        self.send("library-review", "approved")
        first_integration = self.work("integrate", importer, CALL.replace("quantity(n)", "quantity(-n)"))
        self.assertIn("`pending`", self.record.read_text())
        self.send("integration-review", "rejected", issues=["wrong argument"], target="product")
        second = self.work("integrate", importer, CALL)
        self.assertNotEqual(first_integration["session"], second["session"])
        self.assertEqual(self.copy.read_text(), implementation("value > 0"))
        self.send("integration-review", "rejected", issues=["zero"], target="library")
        self.assertNotIn("library-review", self.task.state["approvals"])
        self.work("library", self.source, implementation("value >= 0"))
        self.assertEqual(self.copy.read_text(), implementation("value > 0"))
        self.assertEqual(self.task.state["stage"], "library-review")
        self.send("library-review", "approved")
        self.work("integrate", importer, CALL)
        self.assertEqual(self.copy.read_bytes(), self.source.read_bytes())
        self.send("integration-review", "approved")
        journal = self.document_and_deliver()
        approvals = [line for line in self.task.state["history"] if line.startswith("approve for ")]
        self.assertEqual([line.split()[2] for line in approvals], ["plan", "library-plan", "document"])
        self.assertEqual(journal["olivia"]["push"], "confirmed")
        revision = git(self.factory_remote, "rev-parse", "HEAD")
        self.assertEqual(journal["olivia"]["commit"], revision)
        self.assertEqual(library.pinned(self.product), revision)
        self.assertEqual(git(self.factory_remote, "rev-parse", "HEAD^"), self.base_revision)
        self.assertEqual(git(self.factory_remote, "show", "HEAD:" + FILES[0]),
                         implementation("value >= 0").strip())
        delivered = git(self.factory_remote, "ls-tree", "-r", "--name-only", "HEAD")
        self.assertIn("tests/quantity.c", delivered)
        self.assertNotIn(".olivia/tasks/", delivered)
        self.assertEqual(len(list(self.task.directory.glob("*library-review.md"))), 3)
        self.assertEqual(len(list(self.task.directory.glob("*integration-review.md"))), 3)
