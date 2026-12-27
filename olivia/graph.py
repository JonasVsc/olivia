"""Structural validation only. The receiving session evaluates each condition."""

import hashlib
import json
import os
import posixpath
import re
import subprocess
from contextlib import suppress
from dataclasses import dataclass
from pathlib import Path

from .storage import write


class GraphError(ValueError):
    """A reading instruction or one of its inputs could not be validated."""


_MANDATORY = "## Mandatory reading"
_CONDITIONAL = "## Conditional reading"
_LINK = r"\[(?P<label>[^\[\]]+)\]\((?P<path>[^()]+)\)\."
_RULES = {
    _MANDATORY: re.compile(r"- Read " + _LINK),
    _CONDITIONAL: re.compile(r"- If (?P<condition>[^\[\]]+), read " + _LINK),
}
_ROLES = ("planning", "programming", "review", "stdlib", "documentation")
_VALIDATOR = hashlib.sha256(Path(__file__).read_bytes()).hexdigest()
_CONTAINER = re.compile(
    r" {0,3}(?:(?P<quote>> ?)|(?:[-+*]|[0-9]{1,9}[.)])(?P<space> +|$))"
)
# A backtick fence cannot have backticks in its info string.
_OPEN_FENCE = re.compile(r" {0,3}(`{3,}(?=[^`]*$)|~{3,})")
_BREAK = re.compile(r" {0,3}(?:(?:- *){3,}|(?:\* *){3,}|(?:_ *){3,}|=+ *)$")


def _paragraph(text):
    """Only paragraph text can keep a container open across an outdent."""
    return (bool(text.strip()) and not text.startswith("    ")
            and not re.match(r" {0,3}(?:#{1,6}(?: |$)|<!--|\[[^\]]+\]:)", text)
            and not _BREAK.fullmatch(text) and not _OPEN_FENCE.match(text))


def _windows_change_time(stream):
    import ctypes
    import msvcrt

    # Windows stat reports creation time for ctime. FILE_BASIC_INFO's
    # fourth 64-bit field changes even when a writer restores LastWriteTime.
    handle = ctypes.c_void_p(msvcrt.get_osfhandle(stream.fileno()))
    info = (ctypes.c_longlong * 5)()
    if not ctypes.windll.kernel32.GetFileInformationByHandleEx(handle, 0, info, ctypes.sizeof(info)):
        raise ctypes.WinError()
    return info[3]


def _unfenced(name, text):
    container = None
    parents = []
    paragraph = False
    for number, raw in enumerate(text.splitlines(), 1):
        line = raw.expandtabs(4)
        if not line.strip():
            paragraph = False
            continue
        if container is not None:
            match = container.match(line)
            if match:
                if closing.fullmatch(line, match.end()):
                    container = None
                continue
            # A dedent or the end of a quote ends its example. Inspect the
            # current line again because it may start a real reading section.
            container = None

        # Match enclosing lists and quotes before measuring a new fence's
        # indentation. A blank line can separate an item from its example.
        offset = 0
        lazy = False
        for depth, parent in enumerate(parents):
            continuation = parent.match(line, offset)
            if not continuation:
                # A paragraph may continue without repeating the list or quote
                # prefix. A new block instead ends the unmatched containers.
                if paragraph and not _CONTAINER.match(line, offset) and _paragraph(line[offset:]):
                    lazy = True
                    offset = len(line)
                    break
                del parents[depth:]
                break
            offset = continuation.end()
        while not _BREAK.fullmatch(line, offset) and (part := _CONTAINER.match(line, offset)):
            offset = part.end()
            if part["quote"]:
                parents.append(re.compile(r" {0,3}> ?"))
            else:
                # An empty item, or one starting with indented code, reserves
                # one space after the marker for continuation indentation.
                padding = len(part["space"])
                if offset == len(line) or padding > 4:
                    offset = part.start("space") + 1
                parents.append(re.compile(" " * (offset - part.start())))
        opening = _OPEN_FENCE.match(line, offset)
        if opening:
            paragraph = False
            start = number
            container = re.compile("".join(parent.pattern for parent in parents))
            marker = opening[1]
            closing = re.compile(r" {0,3}" + marker[0] + "{%d,} *" % len(marker))
        else:
            paragraph = lazy or bool(parents and _paragraph(line[offset:]))
            yield number, raw.strip()
    if container is not None:
        raise GraphError(f"{name}:{start}: unclosed code fence")


def _references(name, text):
    section = None
    for number, line in _unfenced(name, text):
        if re.match(r"^#{1,6}(?:\s|$)", line):
            section = line if line in _RULES else None
            continue
        if not line:
            continue
        where = f"{name}:{number}"
        if not section:
            if re.match(r"^- (?:Read|If\b.*\bread)\s+\[", line, re.I):
                raise GraphError(f"{where}: reading declaration outside a reading section")
            continue
        match = _RULES[section].fullmatch(line)
        if not match or not match["label"].strip():
            expected = "a condition and reference" if section == _CONDITIONAL else "a mandatory reference"
            raise GraphError(f"{where}: expected {expected}, got {line!r}")
        if section == _CONDITIONAL and not match["condition"].strip():
            raise GraphError(f"{where}: missing condition")
        yield where, match["path"], section


def _relative(base, path):
    name = posixpath.normpath(posixpath.join(base, path))
    if (not path.lower().endswith(".md") or re.search(r"[\\:#?\s\x00]", path)
            or name.startswith(("/", "../"))):
        raise GraphError(f"expected a relative Markdown path inside Olivia, got {path!r}")
    return name


def _git(root, *args):
    result = subprocess.run(
        ["git", "--no-replace-objects", "--literal-pathspecs", *args],
        cwd=root, capture_output=True,
    )
    if result.returncode:
        raise GraphError(result.stderr.decode("utf-8", "replace").strip() or "Git read failed")
    return result.stdout


@dataclass(frozen=True)
class _Document:
    name: str
    identity: tuple
    stamp: tuple
    text: str


class _Snapshot:
    """Keep lookup paths as well as node identities so alias changes invalidate success."""

    def __init__(self, root, revision):
        self.root = root
        self.revision = revision
        self.pinned = False
        self.files = {}

    def _resolve(self, name):
        # A pinned subtree is virtual. A missing, renamed or redirected working
        # copy of stdlib must not affect the approved Git objects.
        if self.revision is not None and name.startswith("stdlib/"):
            return name
        return (self.root / name).resolve().relative_to(self.root).as_posix()

    def _disk_state(self, name):
        path = self.root / name
        if os.name == "nt":
            with path.open("rb") as stream:
                stat = os.fstat(stream.fileno())
                changed = _windows_change_time(stream)
        else:
            stat = path.stat()
            changed = stat.st_ctime_ns
        identity = ("disk", stat.st_dev, stat.st_ino or name)
        stamp = (stat.st_size, stat.st_mtime_ns, changed, stat.st_mode)
        return identity, stamp

    def _load(self, name):
        name = self._resolve(name)
        if self.revision is not None and name.startswith("stdlib/"):
            if not self.pinned:
                if (not re.fullmatch(r"[0-9a-f]{40}|[0-9a-f]{64}", self.revision)
                        or _git(self.root, "cat-file", "-t", self.revision).strip() != b"commit"):
                    raise GraphError("expected a full Olivia commit hash")
                self.pinned = True
            entry = _git(self.root, "ls-tree", "-z", self.revision, "--", name)
            if not entry.startswith((b"100644 blob ", b"100755 blob ")):
                raise GraphError(f"missing regular file at {self.revision}")
            data = _git(self.root, "cat-file", "blob", self.revision + ":" + name)
            # Two Git paths containing identical bytes can have different parents.
            identity, stamp = ("git", name), (self.revision,)
        else:
            path = self.root / name
            if not path.is_file():
                raise GraphError(f"missing or unreadable file {path}")
            identity, stamp = self._disk_state(name)
            data = path.read_bytes()
        return _Document(name, identity, stamp, data.decode("utf-8-sig"))

    def get(self, name):
        if name not in self.files:
            try:
                self.files[name] = self._load(name)
            except (OSError, RuntimeError, ValueError) as exc:
                raise GraphError(f"{self.root / name}: {exc}") from exc
        return self.files[name]

    def unchanged(self):
        try:
            # Compare all contents, then detect edits to already checked
            # files made while reading the rest of the graph.
            for name, doc in self.files.items():
                if self._load(name) != doc:
                    return False
        except (OSError, RuntimeError, ValueError):
            return False
        return self.disk_unchanged()

    def disk_unchanged(self):
        try:
            for name, doc in self.files.items():
                if self._resolve(name) != doc.name:
                    return False
                if (doc.identity[0] == "disk"
                        and self._disk_state(doc.name) != (doc.identity, doc.stamp)):
                    return False
            return True
        except (OSError, RuntimeError, ValueError):
            return False

    def manifest(self, production):
        digest = hashlib.sha256()
        digest.update(json.dumps([_VALIDATOR, str(self.root), self.revision, production]).encode())
        for path, doc in sorted(self.files.items()):
            digest.update(json.dumps([path, doc.name, doc.identity, doc.stamp, doc.text]).encode())
        return {"paths": sorted(self.files), "digest": digest.hexdigest()}


def read(root: Path, path: str, revision: str | None = None) -> str:
    """Read a single guide with the same revision and path rules as validation."""
    return _Snapshot(root.resolve(), revision).get(_relative("", path)).text


def _routes(name, edges):
    if name == "AGENTS.md":
        for role in _ROLES:
            target = f"guides/{role}.md"
            if (target, _CONDITIONAL) not in edges:
                raise GraphError(f"{name}: missing conditional route to {target}")
    elif name in {f"guides/{role}.md" for role in _ROLES[:3]}:
        if ("stdlib/index.md", _MANDATORY) not in edges:
            raise GraphError(f"{name}: missing mandatory reference to stdlib/index.md")


def _children(snapshot, doc, production, *, root=False):
    edges = set()
    for where, written, section in _references(doc.name, doc.text):
        try:
            name = _relative(posixpath.dirname(doc.name), written)
            child = snapshot.get(name)
        except GraphError as exc:
            raise GraphError(f"{where}: {written} -> {exc}") from exc
        edges.add((child.name, section))
        yield child, f"{where}: {written} -> {child.name}"
    if production:
        _routes("AGENTS.md" if root else doc.name, edges)


def _walk(snapshot, production):
    root = snapshot.get("AGENTS.md")
    stack = [(root, _children(snapshot, root, production, root=True))]
    trail = []
    active = {root.identity: 0}
    complete = set()
    while stack:
        doc, children = stack[-1]
        for child, edge in children:
            if child.identity in active:
                cycle = trail[active[child.identity]:] + [edge]
                raise GraphError("Reading cycle:\n" + "\n".join(cycle))
            if child.name in complete:
                continue
            stack.append((child, _children(snapshot, child, production)))
            active[child.identity] = len(trail) + 1
            trail.append(edge)
            break
        else:
            stack.pop()
            active.pop(doc.identity)
            complete.add(doc.name)
            if trail:
                trail.pop()


def _hit(cache, snapshot, production):
    try:
        saved = json.loads(cache.read_text(encoding="utf-8"))
        paths = saved["paths"]
        if not isinstance(paths, list) or "AGENTS.md" not in paths:
            return False
        for path in paths:
            if not isinstance(path, str) or _relative("", path) != path:
                return False
            snapshot.get(path)
        return saved == snapshot.manifest(production) and snapshot.unchanged()
    except (OSError, ValueError, KeyError, TypeError, RecursionError):
        return False


def validate(root: Path, revision: str | None = None, cache: Path | None = None,
             *, force: bool = False, production: bool = False) -> bool:
    """Return True for a full pass, False for a verified structural cache hit."""
    try:
        root = root.resolve()
    except (OSError, RuntimeError) as exc:
        raise GraphError(f"{root / 'AGENTS.md'}: {exc}") from exc
    if cache:
        if not force and _hit(cache, _Snapshot(root, revision), production):
            return False
        # Even temporary access failures invalidate a previous success.
        with suppress(OSError):
            cache.unlink(missing_ok=True)
    # A second observation catches changes between reading a parent and its
    # descendants. Never approve a graph assembled from inconsistent inputs.
    for _ in range(3):
        snapshot = _Snapshot(root, revision)
        try:
            _walk(snapshot, production)
        except GraphError:
            if not snapshot.unchanged():
                continue
            raise
        if snapshot.unchanged():
            if cache:
                with suppress(OSError):
                    write(cache, json.dumps(snapshot.manifest(production)))
                if not snapshot.disk_unchanged():
                    with suppress(OSError):
                        cache.unlink(missing_ok=True)
                    continue
            return True
    raise GraphError(f"{root / 'AGENTS.md'}: graph inputs changed repeatedly during validation")
