"""Project-local configuration, atomic Markdown checkpoints and file identities."""

from contextlib import contextmanager
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
from uuid import uuid4


class WorkflowError(ValueError):
    """The proposed action would violate the task protocol."""


def require(ok, message):
    if not ok:
        raise WorkflowError(message)


def git(repo, *args):
    command = ["git", "-C", str(repo), *args]
    process = subprocess.run(command, capture_output=True)
    require(not process.returncode, process.stderr.decode(errors="replace").strip())
    return process.stdout.decode("utf-8").rstrip("\r\n")


def repository(path):
    path = Path(path).resolve(strict=True)
    require(Path(git(path, "rev-parse", "--show-toplevel")).samefile(path),
            f"Expected the root of a Git repository at {path}")
    return path


def local_path(base, relative):
    path = base / relative
    require(path.resolve() == path and path.is_relative_to(base),
            f"Unsafe path {path}")
    return path


def write(path, text):
    """An interrupted replacement must leave the previous checkpoint readable."""
    path.parent.mkdir(parents=True, exist_ok=True)
    # Repeating a full backup digest here can exceed the Windows path limit.
    temp = path.with_name(f".{uuid4().hex}.tmp")
    stream = temp.open("x", encoding="utf-8", newline="\n")
    try:
        with stream:
            stream.write(text)
            stream.flush()
            os.fsync(stream.fileno())
        temp.replace(path)
    finally:
        temp.unlink(missing_ok=True)


def encode(data):
    return json.dumps(data, ensure_ascii=False, sort_keys=True, indent=2)


def snapshot(repo, *, code_only=False, library=False):
    """Identify tracked and new files, including deletions, outside task histories."""
    paths = set(git(repo, "ls-files", "-z", "--cached", "--others", "--exclude-standard").split("\0"))
    if library:
        # A local source must be publishable before it can be reviewed or integrated.
        hidden = managed_files(repo, "stdlib").keys() - paths
        hidden.update(name for name in managed_files(repo, "tests", "guides")
                      if name.endswith((".c", ".h", ".py", ".md", ".cmake")) and name not in paths)
        require(not hidden, f"Git ignores required library files: {sorted(hidden)}")
    else:
        # These paths are force-added at delivery, even in products ignoring vendor/.
        paths.update(managed_files(repo, "vendor/olivia"))
    digest = hashlib.sha256()
    for name in sorted(paths):
        if not name or name.startswith(".olivia/tasks/") or name == ".olivia/stdlib.md":
            continue
        if library and not name.startswith(("stdlib/", "tests/", "guides/")):
            continue
        if code_only and name.lower().endswith(".md"):
            continue
        path = local_path(repo, name)
        if not path.exists():
            continue
        require(path.is_file(), f"Unsupported working tree entry {name}")
        digest.update(name.encode() + b"\0" + hashlib.sha256(path.read_bytes()).digest())
    return digest.hexdigest()


def managed_files(base, *names):
    """Track protected sources even if a product's ignore rules hide local copies."""
    result = {}
    for name in names:
        path = local_path(base, name)
        files = path.rglob("*") if path.is_dir() else [path]
        for item in files:
            relative = item.relative_to(base).as_posix()
            if local_path(base, relative).is_file():
                result[relative] = hashlib.sha256(item.read_bytes()).hexdigest()
    return result


def limits(product):
    values = {"Stage": 5, "Issue": 3}
    file = local_path(product, ".olivia/limits.md")
    if file.exists():
        for line in file.read_text(encoding="utf-8").splitlines():
            if not line.strip() or line.startswith("#"):
                continue
            item = re.fullmatch(r"(Stage|Issue) limit: ([1-9][0-9]*)", line)
            require(item, f"Invalid retry setting in {file}: {line}")
            values[item[1]] = int(item[2])
    return values


@contextmanager
def exclusive(path):
    """OS locks are released when the process dies, including during publication."""
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("a+b") as lock:
        if os.name == "nt":
            import msvcrt
            lock.seek(0)
            msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
        else:
            import fcntl
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        yield


def status_text(state):
    lines = [
        f"# Task {state['id']}",
        "",
        f"- Current state: {state['stage']} ({state['mode']})",
        f"- Last completed stage: {state['last'] or 'none'}",
        f"- Next pending step: {pending(state)}",
        f"- One extra attempt authorized: {state['extra'] or 'no'}",
        f"- Blocker: {state['blocker'] or 'none'}",
        f"- Retry limits reached: {', '.join(state['triggers']) or 'none'}",
        f"- Attempt counters: {json.dumps(state['counters'])}",
        f"- Approvals received: {json.dumps(state['approvals'])}",
        f"- Artifact paths: {json.dumps(state['artifacts'])}",
        "",
        "## Attempts and decisions",
        "",
    ]
    lines.extend(f"- {event}" for event in state["history"])
    lines.extend(["", "## Recovery data", "", "```json", encode(state), "```", ""])
    return "\n".join(lines)


def pending(state):
    mode = state["resume"] if state["mode"] == "held" else state["mode"]
    return {
        "ready": "Start " + state["stage"],
        "running": "Finish " + state["stage"],
        "decision": "Approve, request changes or cancel " + state["stage"],
        "feedback": "Supply feedback on " + state["stage"],
        "limit": "Continue once, instruct, replan or cancel",
        "complete": "None, all pushes confirmed",
        "cancelled": "None, locally cancelled",
    }[mode]


def load_status(path):
    text = path.read_text(encoding="utf-8")
    data = text.rsplit("\n```json\n", 1)[1].rsplit("\n```", 1)[0]
    return json.loads(data)
