"""One recoverable Git delivery, driven by the documentation role after approval."""

from collections.abc import Callable
from hashlib import sha256
from io import BytesIO
import os
from pathlib import Path
import re
import subprocess
import uuid

from .library import RECORD, VENDOR
from .storage import local_path


_OID = re.compile(r"[0-9a-f]{40}(?:[0-9a-f]{24})?")


class PublicationError(RuntimeError):
    """Publication is paused. The journal still identifies the pending operation."""


def _git(repo, *args, paths=None, predicate=False):
    # Do not let an inherited index or worktree redirect an approved operation.
    env = os.environ.copy()
    for name in ("GIT_DIR", "GIT_WORK_TREE", "GIT_INDEX_FILE", "GIT_COMMON_DIR",
                 "GIT_OBJECT_DIRECTORY", "GIT_NAMESPACE", "GIT_LITERAL_PATHSPECS"):
        env.pop(name, None)
    env["GIT_TERMINAL_PROMPT"] = "0"
    try:
        return subprocess.run(["git", *args], cwd=repo, env=env, capture_output=True,
                              input=paths, check=True, timeout=120).stdout
    except subprocess.CalledProcessError as error:
        if predicate and error.returncode == 1:
            return None
        detail = (error.stderr or b"").decode(errors="replace").strip()
        # Remote errors can contain credentials embedded in URLs.
        detail = re.sub(r"(://)[^/\s]*@", r"\1***@", detail)
        raise PublicationError(f"git {args[0]} failed ({error.returncode}) {detail}") from error
    except (OSError, subprocess.TimeoutExpired) as error:
        raise PublicationError(f"git {args[0]} unavailable or timed out") from error


def _read(repo, *args):
    return _git(repo, *args).decode().strip()


def _matches(repo, *args):
    """Many Git predicates distinguish a negative result from an execution error."""
    return _git(repo, *args, predicate=True) is not None


def _head(repo):
    oid = _git(repo, "rev-parse", "--verify", "--quiet", "HEAD", predicate=True)
    return oid.decode().strip() if oid else None


def product_uncommitted(product: Path, journal: dict) -> bool:
    """Only rewrite status if the product branch is still at its pre-commit tip."""
    entry = journal.get("product")
    if not entry or entry["commit"]:
        return False
    try:
        return (_read(product, "symbolic-ref", "HEAD") == entry["branch"]
                and _head(product) == entry["base"])
    except PublicationError:
        return False


def _destination(repo):
    if Path(_read(repo, "rev-parse", "--show-toplevel")).resolve() != repo.resolve():
        raise PublicationError(f"Expected a repository root at {repo}")
    branch = _read(repo, "symbolic-ref", "HEAD")
    urls = _read(repo, "remote", "get-url", "--push", "--all", "origin").splitlines()
    if len(urls) != 1 or not urls[0] or not branch.startswith("refs/heads/"):
        raise PublicationError(f"Expected one origin push URL and a local branch in {repo}")
    return branch, urls[0]


def _recover(repo, entry, save):
    """Recognize the narrow crash window between git commit and saving its ID."""
    head = _head(repo)
    oid = entry["commit"]
    if not oid and head == entry["base"]:
        return
    marker = "Olivia-Delivery: " + entry["marker"]
    if not oid:
        oid = _read(repo, "log", "--format=%H", "--fixed-strings", "--grep=" + marker)
    if not head or not _OID.fullmatch(oid):
        raise PublicationError("Cannot identify a unique local task commit")
    expected = [entry["base"]] if entry["base"] else []
    if (_read(repo, "show", "-s", "--format=%P", oid).split() != expected
            or marker not in _read(repo, "show", "-s", "--format=%B", oid).splitlines()
            or not _matches(repo, "merge-base", "--is-ancestor", oid, head)):
        raise PublicationError("The local history no longer matches the approved task")
    if not entry["commit"]:
        entry["commit"] = oid
        save()


def _selected(path, product, task):
    if product:
        return not path.startswith(b".olivia/tasks/") or path.startswith(f".olivia/tasks/{task}/".encode())
    return path.startswith((b"stdlib/", b"tests/", b"guides/"))


def _verify_files(repo, entry, product, expected):
    """Check staged or committed blobs, including the complete managed directories."""
    commit = entry["commit"]
    if commit:
        listing = _git(repo, "--no-replace-objects", "ls-tree", "-rz", commit)
    else:
        listing = _git(repo, "ls-files", "--stage", "-z")
    managed = (RECORD, VENDOR, ".olivia/tasks/" + entry["task"]) if product else ("stdlib",)
    prefixes = tuple(path + "/" for path in managed)
    objects = {}
    scope = sha256()
    for row in listing.split(b"\0"):
        if not row:
            continue
        info, raw = row.split(b"\t", 1)
        name = raw.decode(errors="surrogateescape")
        # ls-tree emits mode/type/oid. ls-files emits mode/oid/stage.
        mode, second, third = info.split()
        oid = third if commit else second
        # The product status contains this digest and is verified separately.
        if _selected(raw, product, entry["task"]) and not (
                product and name == f".olivia/tasks/{entry['task']}/status.md"):
            scope.update(mode + b" " + oid + b"\t" + raw + b"\0")
        if name not in expected:
            if name in managed or name.startswith(prefixes):
                raise PublicationError(f"Unexpected file in publication: {name}")
            continue
        if mode not in (b"100644", b"100755") or (not commit and third != b"0"):
            raise PublicationError(f"Expected a regular, resolved file at {name}")
        objects[name] = oid
    missing = expected.keys() - objects.keys()
    if missing:
        raise PublicationError(f"Missing required files in publication: {sorted(missing)}")

    # Batch by object ID so arbitrary file names never enter the line-based protocol.
    request = b"".join(oid + b"\n" for oid in objects.values())
    data = BytesIO(_git(repo, "--no-replace-objects", "cat-file", "--batch", paths=request))
    for name, oid in objects.items():
        header = data.readline().split()
        if len(header) != 3 or header[:2] != [oid, b"blob"] or not header[2].isdigit():
            raise PublicationError(f"Cannot verify published object for {name}")
        blob = data.read(int(header[2]))
        if data.read(1) != b"\n" or sha256(blob).hexdigest() != expected[name]:
            raise PublicationError(f"Unexpected contents in {commit or 'index'} for {name}")
        if not commit:
            path = local_path(repo, name)
            if not path.is_file() or path.read_bytes() != blob:
                raise PublicationError(f"Working file changed before commit: {name}")
    # Ordinary product files may use Git line-ending filters. Compare their
    # staged object identities with the actual commit, including on recovery.
    if not commit:
        entry["staged"] = scope.hexdigest()
    elif entry.get("staged") and entry["staged"] != scope.hexdigest():
        raise PublicationError("Committed files differ from the approved index")


def _commit(repo, entry, url, product, check, required, save):
    """Commit an explicit path list. A sibling task may even be staged already."""
    task = entry["task"]
    records = ".olivia/tasks/" + task
    folders = ["stdlib", "tests", "guides"]
    if product:
        if not (repo / records / "status.md").is_file():
            raise PublicationError("Missing task status before product commit")
        check()
        _git(repo, "add", "-A", "--", ".", ":(exclude,glob)[.]olivia/tasks/**")
        paths = [records]
        for path in (RECORD, VENDOR):
            if (repo / path).exists():
                paths.append(path)
        check()
        _git(repo, "add", "-A", "-f", "--", *paths)
    else:
        paths = [p for p in folders if (repo / p).exists() or _git(repo, "ls-files", "--", p)]
        if not paths:
            raise PublicationError("No library files to publish")
        check()
        _git(repo, "add", "-A", "--", *paths)

    staged = _git(repo, "diff", "--cached", "--no-renames", "--name-only", "-z").split(b"\0")
    files = [p for p in staged if p and _selected(p, product, task)]
    if not files:
        raise PublicationError("No changes in the approved paths")
    check()
    expected = None
    if required is not None:
        expected = required().copy()
        _verify_files(repo, entry, product, expected)
        save()
        if product:
            # Persist the approved index in the recoverable status. Only status
            # can change in this step, and its bytes are checked separately.
            refreshed = required().copy()
            if refreshed != expected:
                _git(repo, "add", "-f", "--", records + "/status.md")
                staged_digest = entry["staged"]
                _verify_files(repo, entry, product, refreshed)
                if entry["staged"] != staged_digest:
                    raise PublicationError("Index changed while sealing publication status")
                expected = refreshed
    if _destination(repo) != (entry["branch"], url) or _head(repo) != entry["base"]:
        raise PublicationError("Branch, tip or origin changed while preparing publication")
    _git(repo, "--literal-pathspecs", "commit", "--only", "--pathspec-from-file=-",
         "--pathspec-file-nul", "-m", f"Deliver Olivia task {task}",
         "-m", "Olivia-Delivery: " + entry["marker"], paths=b"\0".join(files) + b"\0")
    return expected


def _contains(repo, url, branch, oid, check):
    # Query the actual destination, never a stale local origin/branch reference.
    found = _read(repo, "ls-remote", "--refs", "--", url, branch)
    if not found:
        return False
    fields = found.split()
    if len(fields) != 2 or fields[1] != branch or not _OID.fullmatch(fields[0]):
        raise PublicationError(f"Cannot identify remote tip of {branch}")
    tip = fields[0]
    if tip == oid:
        return True
    if not _matches(repo, "rev-parse", "--verify", "--quiet", tip + "^{commit}"):
        # A later release can advance the remote without updating this checkout.
        check()
        _git(repo, "fetch", "--no-tags", "--no-write-fetch-head", "--no-recurse-submodules",
             "--", url, branch)
    return _matches(repo, "merge-base", "--is-ancestor", oid, tip)


def _deliver(repo, url, entry, save, check, before_commit, required):
    _recover(repo, entry, save)
    product = before_commit is not None
    expected = None
    if not entry["commit"]:
        check()
        if before_commit:
            before_commit()
        expected = _commit(repo, entry, url, product, check, required, save)
        _recover(repo, entry, save)
    oid, branch = entry["commit"], entry["branch"]
    if not oid:
        raise PublicationError("Missing local commit after publication attempt")
    check()
    if required is not None:
        # commit --only re-reads files. Verify the actual commit even on recovery.
        _verify_files(repo, entry, product, required() if expected is None else expected)
    if not _contains(repo, url, branch, oid, check):
        if entry["push"] == "confirmed":
            raise PublicationError("Previously confirmed commit has disappeared from the remote")
        entry["push"] = "unconfirmed"
        save()
        check()
        if _destination(repo) != (branch, url):
            raise PublicationError("Publication destination changed before push")
        _git(repo, "-c", "remote.origin.mirror=false", "push", "--no-follow-tags",
             "--recurse-submodules=no", "--", "origin", f"{oid}:{branch}")
        if not _contains(repo, url, branch, oid, check):
            raise PublicationError(f"Push of {oid} to {branch} could not be confirmed")
    if entry["push"] != "confirmed":
        entry["push"] = "confirmed"
        save()
    check()
    return oid


def publish(root: Path, product: Path, task: str, changed: bool, journal: dict,
            save: Callable[[], None], check: Callable[[], None],
            finalize: Callable[[str | None], None],
            required: Callable[[str], dict[str, str]] | None = None) -> None:
    """Persist intent before acting. The caller owns the task lock and user decisions.

    If supplied, required(name) returns approved SHA-256 digests by repository path,
    including all stdlib or product task and vendor files, even when ignored by Git.
    """
    if not re.fullmatch(r"[A-Za-z0-9_-]+", task) or root.resolve() == product.resolve():
        raise PublicationError("Invalid task or repository pair")
    repos = {"olivia": root, "product": product} if changed else {"product": product}
    if journal and set(journal) != set(repos):
        raise PublicationError("Publication scope differs from the original delivery")
    check()
    try:
        destinations = {name: _destination(repo) for name, repo in repos.items()}
        if not journal:
            initial = {}
            for name, repo in repos.items():
                branch, url = destinations[name]
                initial[name] = dict(task=task, marker=uuid.uuid4().hex, branch=branch,
                                     endpoint=sha256(url.encode()).hexdigest(), base=_head(repo),
                                     commit=None, push="pending")
            journal.update(initial)
            save()
        revision = None
        for name, repo in repos.items():
            entry = journal[name]
            branch, url = destinations[name]
            if (entry["task"] != task or entry["branch"] != branch
                    or entry["endpoint"] != sha256(url.encode()).hexdigest()):
                raise PublicationError(f"Task, branch or origin changed in {repo}")
            callback = (lambda: finalize(revision)) if name == "product" else None
            verify = (lambda: required(name)) if required is not None else None
            revision = _deliver(repo, url, entry, save, check, callback, verify)
    except PublicationError as error:
        outcomes = []
        for name in repos:
            state = journal.get(name, {})
            outcomes.append(f"{name} commit {state.get('commit') or 'pending'}, "
                            f"push {state.get('push', 'pending')}")
        raise PublicationError(str(error).rstrip(".") + ". " + ". ".join(outcomes)) from error
