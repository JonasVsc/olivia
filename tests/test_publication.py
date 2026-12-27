"""Delivery exercises real commits and pushes, always to disposable local remotes."""

import copy
from hashlib import sha256
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from olivia.publication import PublicationError, product_uncommitted, publish


def isolate_git(test):
    """Keep the caller's Git settings out of the disposable repositories."""
    run = subprocess.run

    def local_run(command, *args, **kwargs):
        if command[0] == "git":
            # Clearing os.environ can lose inherited empty values on Windows.
            source = kwargs.get("env", os.environ)
            env = {k: v for k, v in source.items() if not k.startswith("GIT_")}
            env.update(GIT_CONFIG_NOSYSTEM="1", GIT_CONFIG_GLOBAL=os.devnull, LC_ALL="C",
                       GIT_SSH=sys.executable, GIT_SSH_VARIANT="simple", GIT_TERMINAL_PROMPT="0")
            kwargs["env"] = env
        return run(command, *args, **kwargs)

    test.enterContext(patch.object(subprocess, "run", local_run))


def git(repo, *args):
    return subprocess.check_output(
        ["git", *args], cwd=repo, stderr=subprocess.PIPE, encoding="utf-8"
    ).strip()


def put(path, content="data\n"):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8", newline="\n")


def connect(repo, remote):
    """Exercise the Git wire protocol without sockets, MSYS, credentials or an SSH server."""
    put(repo / ".git/info/exclude", "/transport.py\n")
    put(repo / "transport.py", """import shlex, subprocess, sys
from pathlib import Path
service, path = shlex.split(sys.argv[1])
target = Path(__file__).parent.parent / Path(path).name
if service == "git-receive-pack" and (target / "reject").exists():
    sys.exit(1)
assert service in ("git-receive-pack", "git-upload-pack")
sys.exit(subprocess.call(["git", service[4:], str(target)]))
""")
    git(repo, "remote", "add", "origin", "ssh://transport.py/" + remote.name)


class PublicationTests(unittest.TestCase):
    def setUp(self):
        local = tempfile.TemporaryDirectory()
        self.addCleanup(local.cleanup)
        self.home = Path(local.name)
        isolate_git(self)
        self.product = self.repo("product")
        self.root = self.repo("Olivia")
        self.task = self.product / ".olivia/tasks/001"
        put(self.task / "status.md")
        put(self.product / "part.c")
        put(self.root / "stdlib/part.c")
        put(self.root / "tests/part.c")
        put(self.root / "guides/part.md")
        self.state = {}
        self.saves = []
        self.finalized = []

    def repo(self, name):
        repo = self.home / name
        remote = self.home / (name + ".git")
        git(self.home, "init", "-b", "main", str(repo))
        git(self.home, "init", "--bare", "-b", "main", str(remote))
        git(repo, "config", "user.name", "Test")
        git(repo, "config", "user.email", "test@example.invalid")
        connect(repo, remote)
        return repo

    def remote(self, repo):
        return self.home / (repo.name + ".git")

    def save(self):
        self.saves.append(copy.deepcopy(self.state))

    def finalize(self, revision):
        self.finalized.append(revision)
        if revision:
            self.assertEqual(self.state["olivia"]["push"], "confirmed")
            put(self.product / ".olivia/stdlib.md", revision + "\n")
            put(self.product / "vendor/olivia/part.c")

    def deliver(self, changed=True, check=lambda: None, save=None, required=None):
        publish(self.root, self.product, "001", changed, self.state,
                save or self.save, check, self.finalize, required=required)

    def files(self, repo):
        return set(git(self.remote(repo), "ls-tree", "-r", "--name-only", "HEAD").splitlines())

    def reject(self, repo):
        hook = self.remote(repo) / "reject"
        put(hook)
        return hook

    def test_ignored_header_blocks_library_commit(self):
        put(self.root / ".gitignore", "*.h\n")
        put(self.root / "stdlib/part.h")
        required = {name: sha256(b"data\n").hexdigest()
                    for name in ("stdlib/part.c", "stdlib/part.h")}
        with self.assertRaisesRegex(PublicationError, "stdlib/part.h"):
            self.deliver(required=lambda name: required)
        self.assertFalse(git(self.root, "rev-list", "--all"))
        self.assertFalse(git(self.remote(self.root), "rev-list", "--all"))
        self.assertFalse(self.finalized)

    def test_normalized_source_blocks_library_commit(self):
        put(self.root / ".gitattributes", "stdlib/*.c text eol=lf\n")
        source = self.root / "stdlib/part.c"
        source.write_bytes(b"int value;\r\n")
        required = {"stdlib/part.c": sha256(source.read_bytes()).hexdigest()}
        with self.assertRaisesRegex(PublicationError, "index.*stdlib/part.c"):
            self.deliver(required=lambda name: required)
        self.assertFalse(git(self.root, "rev-list", "--all"))
        self.assertFalse(self.finalized)

    def test_missing_task_record_blocks_product_commit(self):
        required = {f".olivia/tasks/001/{name}.md": sha256(b"data\n").hexdigest()
                    for name in ("status", "rejected")}
        with self.assertRaisesRegex(PublicationError, "rejected.md"):
            self.deliver(False, required=lambda name: required)
        self.assertTrue(product_uncommitted(self.product, self.state))
        self.assertFalse(git(self.product, "rev-list", "--all"))

    def test_unexpected_vendor_file_blocks_product_commit(self):
        put(self.product / "vendor/olivia/unapproved.c")
        required = {".olivia/tasks/001/status.md": sha256(b"data\n").hexdigest()}
        with self.assertRaisesRegex(PublicationError, "unapproved.c"):
            self.deliver(False, required=lambda name: required)
        self.assertFalse(git(self.product, "rev-list", "--all"))

    def test_changed_record_after_staging(self):
        record = self.task / "rejected.md"
        put(record)
        required = {f".olivia/tasks/001/{name}.md": sha256(b"data\n").hexdigest()
                    for name in ("status", "rejected")}

        def after_staging(name):
            self.assertEqual(name, "product")
            put(record, "edited after staging\n")
            return required

        with self.assertRaisesRegex(PublicationError, "rejected.md"):
            self.deliver(False, required=after_staging)
        self.assertTrue(product_uncommitted(self.product, self.state))
        self.assertFalse(git(self.product, "rev-list", "--all"))

    def test_changed_during_commit_cannot_be_pushed_on_retry(self):
        record = self.product / ".olivia/stdlib.md"
        put(record)
        required = {name: sha256(b"data\n").hexdigest()
                    for name in (".olivia/tasks/001/status.md", ".olivia/stdlib.md")}
        original = subprocess.run

        def change(command, *args, **kwargs):
            if "commit" not in command:
                return original(command, *args, **kwargs)
            # commit --only reads the working file again, even when the index was correct.
            put(record, "different bytes during commit\n")
            try:
                return original(command, *args, **kwargs)
            finally:
                put(record)

        with patch("olivia.publication.subprocess.run", change):
            with self.assertRaisesRegex(PublicationError, "stdlib.md"):
                self.deliver(False, required=lambda name: required)
        oid = git(self.product, "rev-parse", "HEAD")
        self.assertEqual(self.state["product"]["commit"], oid)
        self.assertFalse(product_uncommitted(self.product, self.state))
        with self.assertRaisesRegex(PublicationError, "stdlib.md"):
            self.deliver(False, required=lambda name: required)
        self.assertFalse(git(self.remote(self.product), "rev-list", "--all"))
        self.assertEqual(git(self.product, "rev-parse", "HEAD"), oid)

    def test_product_only(self):
        """Even ignored history is delivered, while a staged sibling stays unpublished."""
        put(self.product / ".olivia/tasks/002/status.md")
        git(self.product, "add", ".olivia/tasks/002")
        put(self.product / ".gitignore", ".olivia/\nvendor/\n")
        put(self.task / "review 1.md")
        put(self.task / "round-two/rejected.md")
        put(self.product / ".olivia/stdlib.md")
        put(self.product / "vendor/olivia/part.c")
        required = {name: sha256(b"data\n").hexdigest() for name in (
            ".olivia/tasks/001/status.md", ".olivia/tasks/001/review 1.md",
            ".olivia/tasks/001/round-two/rejected.md", ".olivia/stdlib.md",
            "vendor/olivia/part.c",
        )}
        self.deliver(False, required=lambda name: required)
        self.assertEqual(self.finalized, [None])
        self.assertEqual(set(self.state), {"product"})
        self.assertEqual(self.files(self.product), {
            ".gitignore", ".olivia/tasks/001/status.md", ".olivia/tasks/001/review 1.md",
            ".olivia/tasks/001/round-two/rejected.md", "part.c",
            ".olivia/stdlib.md", "vendor/olivia/part.c",
        })
        self.assertEqual(git(self.product, "diff", "--cached", "--name-only"),
                         ".olivia/tasks/002/status.md")
        self.assertEqual(git(self.root, "branch", "--list"), "")

    def test_olivia_push_failure_then_recovery(self):
        """A failed library push gates product creation and retains its exact local commit."""
        hook = self.reject(self.root)
        put(self.root / "unrelated.txt")
        git(self.root, "add", "unrelated.txt")
        with self.assertRaises(PublicationError):
            self.deliver()
        oid = git(self.root, "rev-parse", "HEAD")
        self.assertEqual(self.state["olivia"]["commit"], oid)
        self.assertNotEqual(self.state["olivia"]["push"], "confirmed")
        self.assertFalse(self.finalized)
        self.assertEqual(git(self.product, "branch", "--list"), "")
        hook.unlink()
        self.deliver()
        self.assertEqual(self.finalized, [oid])
        self.assertEqual(git(self.remote(self.root), "rev-parse", "HEAD"), oid)
        self.assertEqual(self.files(self.root), {"stdlib/part.c", "tests/part.c", "guides/part.md"})
        self.assertEqual(git(self.remote(self.product), "show", "HEAD:.olivia/stdlib.md"), oid)

    def test_only_retry_product(self):
        """Rechecking a confirmed library never pushes it twice or re-creates the product."""
        hook = self.reject(self.product)
        with self.assertRaises(PublicationError):
            self.deliver()
        self.assertEqual(self.state["olivia"]["push"], "confirmed")
        oid = self.state["product"]["commit"]
        self.assertTrue(oid)
        hook.unlink()
        self.deliver()
        self.assertEqual(self.state["product"]["push"], "confirmed")
        self.assertEqual(git(self.remote(self.product), "rev-parse", "HEAD"), oid)
        self.assertEqual(len(self.finalized), 1)

    def test_remote_advanced(self):
        """Graph interruption followed by another publisher must not change the approved hash."""
        def check():
            if self.state.get("olivia", {}).get("push") == "confirmed":
                raise ValueError("reading graph broken")

        with self.assertRaisesRegex(ValueError, "reading graph"):
            self.deliver(check=check)
        oid = self.state["olivia"]["commit"]
        self.assertFalse(self.finalized)
        other = self.home / "other"
        git(self.home, "init", "-b", "main", str(other))
        connect(other, self.remote(self.root))
        git(other, "fetch", "origin", "main")
        git(other, "checkout", "-B", "main", "FETCH_HEAD")
        put(other / "stdlib/part.c", "a later release\n")
        git(other, "-c", "user.name=Test", "-c", "user.email=a@example.com",
            "commit", "-am", "newer release")
        git(other, "push", "origin", "main")
        self.deliver()
        self.assertEqual(self.finalized, [oid])
        self.assertEqual(git(self.remote(self.product), "show", "HEAD:.olivia/stdlib.md"), oid)

    def test_lost_acknowledgement(self):
        """A remote success survives a lost reply and an outage without a duplicate push."""
        calls = []
        original = subprocess.run

        def disconnect(command, *args, **kwargs):
            result = original(command, *args, **kwargs)
            if "push" in command:
                calls.append(command)
                raise subprocess.CalledProcessError(1, command, stderr=b"lost reply")
            return result

        with patch("olivia.publication.subprocess.run", disconnect):
            with self.assertRaises(PublicationError):
                self.deliver(False)
            remote = self.remote(self.product)
            offline = remote.rename(self.home / "offline")
            with self.assertRaises(PublicationError):
                self.deliver(False)
            offline.rename(remote)
            self.deliver(False)
        self.assertEqual(len(calls), 1)
        self.assertEqual(self.state["product"]["push"], "confirmed")

    def test_commit_interruption(self):
        """Crashing after commit but before persisting its ID must recover the same commit."""
        def crash():
            if self.state["product"].get("commit"):
                raise KeyboardInterrupt()
            self.save()

        with self.assertRaises(KeyboardInterrupt):
            self.deliver(False, save=crash)
        oid = git(self.product, "rev-parse", "HEAD")
        self.state = self.saves[-1]
        self.assertFalse(product_uncommitted(self.product, self.state))
        self.deliver(False)
        self.assertEqual(git(self.remote(self.product), "rev-parse", "HEAD"), oid)
        self.assertEqual(self.finalized, [None])

    def test_fail_closed(self):
        """A new destination at recovery cannot receive the pending commit."""
        self.reject(self.product)
        with self.assertRaises(PublicationError):
            self.deliver(False)
        git(self.product, "remote", "set-url", "origin", str(self.remote(self.root)))
        with self.assertRaises(PublicationError):
            self.deliver(False)
        self.assertEqual(git(self.remote(self.root), "branch", "--list"), "")

    def test_preserve_sibling_changes(self):
        """Track deletions, renames and Git pathspec punctuation without staging a sibling."""
        sibling = self.product / ".olivia/tasks/002/status.md"
        put(sibling, "previous\n")
        original = self.product / "old file.c"
        put(original)
        git(self.product, "add", "--", "old file.c", ".olivia/tasks/002")
        git(self.product, "commit", "-m", "initial")
        git(self.product, "push", "origin", "main")
        original.rename(self.product / "[1].c")
        put(sibling, "unrelated task\n")
        self.deliver(False)
        self.assertEqual(self.files(self.product), {
            ".olivia/tasks/001/status.md", ".olivia/tasks/002/status.md", "part.c", "[1].c",
        })
        self.assertEqual(git(self.remote(self.product), "show", "HEAD:.olivia/tasks/002/status.md"),
                         "previous")
        self.assertEqual(git(self.product, "diff", "--name-only"), ".olivia/tasks/002/status.md")
        self.assertEqual(git(self.product, "diff", "--cached", "--name-only"), "")

    def test_branch_changed(self):
        """A branch change during finalization cannot put a commit on a different branch."""
        def switch(revision):
            git(self.product, "switch", "-c", "different")

        self.finalize = switch
        with self.assertRaises(PublicationError):
            self.deliver(False)
        self.assertEqual(git(self.product, "branch", "--list"), "")
        self.assertFalse(product_uncommitted(self.product, self.state))
