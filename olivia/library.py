"""Select a closed set of C23 sources and bind it to one product and revision."""

from functools import wraps
from hashlib import sha256
import os
from pathlib import Path
import posixpath
import re
import stat
import subprocess
import tempfile


class LibraryError(ValueError):
    """The source, destination or provenance cannot be verified."""


RECORD = ".olivia/stdlib.md"
VENDOR = "vendor/olivia"
_HASH = re.compile(r"[0-9a-f]{40}(?:[0-9a-f]{24})?")
_NAME = re.compile(r"[A-Za-z0-9_][A-Za-z0-9_.-]*")
_DEVICE = re.compile(r"(?:con|prn|aux|nul|com[0-9]|lpt[0-9])(?:\..*)?", re.I)
_SYSTEM_HEADERS = {
    f"<{name}.h>" for name in (
        "assert complex ctype errno fenv float inttypes iso646 limits locale math setjmp signal "
        "stdalign stdarg stdatomic stdbit stdbool stdckdint stddef stdint stdio stdlib stdnoreturn "
        "string tgmath threads time uchar wchar wctype"
    ).split()
}


def _io(operation):
    @wraps(operation)
    def run(*args, **kwargs):
        try:
            return operation(*args, **kwargs)
        except (OSError, UnicodeError) as exc:
            raise LibraryError(f"{operation.__name__}: {exc}") from exc
    return run


def _path(root, relative):
    """Do not follow links, including Windows junctions, on either side of the copy."""
    path = root
    for part in relative.split("/"):
        path /= part
        try:
            info = path.lstat()
        except FileNotFoundError:
            continue
        if stat.S_ISLNK(info.st_mode) or getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT:
            raise LibraryError(f"Linked library path: {path}")
        if not (stat.S_ISREG(info.st_mode) or stat.S_ISDIR(info.st_mode)):
            raise LibraryError(f"Unsupported library path: {path}")
    return path


def _walk(root, relative):
    directory = _path(root, relative)
    if directory.exists():
        for child in directory.iterdir():
            name = child.relative_to(root).as_posix()
            path = _path(root, name)
            if path.is_dir():
                yield from _walk(root, name)
            else:
                yield name, path


def _source(name):
    if not (isinstance(name, str) and name.startswith("stdlib/") and name.endswith((".h", ".c"))
            and all(_NAME.fullmatch(p) and not _DEVICE.fullmatch(p) and not p.endswith(".")
                    for p in name.split("/"))):
        raise LibraryError(f"Expected a portable stdlib/*.c or stdlib/*.h path, got {name!r}")
    return name


def _destination(name):
    return f"{VENDOR}/{_source(name).removeprefix('stdlib/')}"


def _check_case(names):
    # A later removal of an old spelling would delete the new copy on Windows.
    spellings = {}
    for name in names:
        while name:
            existing = spellings.setdefault(name.casefold(), name)
            if existing != name:
                raise LibraryError(f"Case collision between {existing} and {name}")
            name = posixpath.dirname(name)


def _git(root, *args):
    result = subprocess.run(["git", "--no-replace-objects", *args], cwd=root, capture_output=True)
    if result.returncode:
        raise LibraryError(result.stderr.decode(errors="replace").strip() or "Cannot read Olivia revision")
    return result.stdout


def _tree(root, revision):
    """List one immutable tree or the proposed working revision. Read only selected blobs."""
    if revision is None:
        entries = dict(_walk(root, "stdlib"))
    else:
        if not (isinstance(revision, str) and _HASH.fullmatch(revision)
                and _git(root, "rev-parse", "--verify", revision + "^{commit}").strip() == revision.encode()):
            raise LibraryError(f"Expected a full Olivia commit hash, got {revision!r}")
        entries = {}
        for row in _git(root, "ls-tree", "-rz", revision, "--", "stdlib").split(b"\0"):
            if row:
                info, path = row.split(b"\t", 1)
                mode, _, oid = info.split()
                if mode not in (b"100644", b"100755"):
                    raise LibraryError(f"Expected a regular file at {path!r}")
                entries[path.decode()] = oid.decode()
    sources = {_source(p): value for p, value in entries.items() if not p.endswith(".md")}
    _check_case(sources)
    return sources


# Consume preprocessing numbers as a unit so C23 digit separators cannot
# open a character constant that swallows the start of a comment.
_TOKENS = re.compile(r"""
    //[^\n]* | /\*.*?\*/
    | \b[0-9](?:[eEpP][+-] | '\w | [\w.])*
    | "(?:[^"\\\n]|\\.)*" | '(?:[^'\\\n]|\\.)*'
""", re.S | re.X)
_DIRECTIVE = re.compile(r"^\s*(?:#|%:)\s*(include(?:_next)?|embed)\b(.*)")


def _dependencies(name, data, tree):
    companion = name[:-1] + ("h" if name.endswith(".c") else "c")
    needed = {companion} if companion in tree else set()
    source = re.sub(r"\\\r?\n", "", data.decode("utf-8-sig"))
    source = _TOKENS.sub(lambda m: " " if m[0].startswith("/") else m[0], source)
    for line in source.splitlines():
        directive = _DIRECTIVE.match(line)
        if not directive:
            continue
        kind, target = directive[1], directive[2].strip()
        if kind == "include" and target in _SYSTEM_HEADERS:
            continue
        match = re.fullmatch(r'"([A-Za-z0-9_./-]+\.h)"', target)
        if kind != "include" or not match:
            raise LibraryError(f"{name}: unsupported C23 directive {line!r}")
        # Resolve inside the relocatable subtree. Stepping out and re-entering
        # via ../stdlib/ would break once the files move under vendor/olivia/.
        parent = posixpath.dirname(name.removeprefix("stdlib/"))
        path = "stdlib/" + posixpath.normpath(posixpath.join(parent, match[1]))
        if _source(path) not in tree:
            raise LibraryError(f"{name}: missing dependency {path}")
        needed.add(path)
    return sorted(needed)


def _selection(root, revision, files):
    if not isinstance(files, list) or not files:
        raise LibraryError("Supply the complete, nonempty list of approved source paths")
    pending = [_source(name) for name in files]
    tree = _tree(root, revision)
    contents, dependencies = {}, {}
    while pending:
        name = pending.pop()
        if name in contents:
            continue
        if name not in tree:
            raise LibraryError(f"Missing library file {name} in {revision or 'working tree'}")
        entry = tree[name]
        data = entry.read_bytes() if revision is None else _git(root, "cat-file", "blob", entry)
        contents[name] = data
        dependencies[name] = _dependencies(name, data, tree)
        pending.extend(dependencies[name])
    return {_destination(k): v for k, v in contents.items()}, dependencies


@_io
def check_sources(root: Path) -> None:
    """Check library file kinds and dependencies. The programmer also builds and tests in C23."""
    tree = _tree(root, None)
    for name, path in tree.items():
        _dependencies(name, path.read_bytes(), tree)


def _render(task, revision, dependencies):
    if not isinstance(task, str) or not _NAME.fullmatch(task):
        raise LibraryError(f"Invalid integration task ID {task!r}")
    rows = [
        "# Olivia stdlib", "",
        "| Field | Value |", "| --- | --- |",
        f"| Olivia source commit | `{revision or 'pending'}` |",
        f"| Last integration task | `{task}` |", "",
        "## Incorporated files", "",
        "| Source | Destination | File dependencies |", "| --- | --- | --- |",
    ]
    for name, deps in sorted(dependencies.items()):
        links = ", ".join(f"`{p}`" for p in deps) or "—"
        rows.append(f"| `{name}` | `{_destination(name)}` | {links} |")
    return "\n".join(rows) + "\n"


def _parse_record(path, data):
    source = re.search(r"^\| Olivia source commit \| `([^`]+)` \|$", data, re.M)
    task = re.search(r"^\| Last integration task \| `([^`]+)` \|$", data, re.M)
    if not task or not source or not (source[1] == "pending" or _HASH.fullmatch(source[1])):
        raise LibraryError(f"Invalid task or revision in {path}")
    revision = None if source[1] == "pending" else source[1]
    deps = {}
    for line in data.splitlines():
        if line.startswith("| `"):
            fields = re.findall(r"`([^`]+)`", line)
            if len(fields) < 2:
                raise LibraryError(f"Invalid file entry in {path}")
            name, _, *needs = fields
            deps[_source(name)] = needs
    if not deps or any(d not in deps for links in deps.values() for d in links):
        raise LibraryError(f"Incomplete library selection in {path}")
    if data != _render(task[1], revision, deps):
        raise LibraryError(f"Invalid provenance table in {path}")
    return revision, deps


def _record(product):
    path = _path(product, RECORD)
    if not path.exists():
        return None, {}
    return _parse_record(path, path.read_text(encoding="utf-8"))


@_io
def pinned(product: Path) -> str | None:
    """Return this product's exact revision, or None for absent or pending integration."""
    return _record(product)[0]


def _pinned_selection(root, revision, dependencies):
    if not dependencies:
        return {}
    if revision is None:
        raise LibraryError(f"Cannot use a pending revision in {RECORD}")
    contents, expected = _selection(root, revision, list(dependencies))
    if dependencies != expected:
        raise LibraryError(f"File dependencies in {RECORD} differ from {revision}")
    return contents


def _verify_files(product, revision, contents):
    present = dict(_walk(product, VENDOR))
    if present.keys() != contents.keys():
        raise LibraryError(f"Unexpected or missing files: {sorted(present.keys() ^ contents.keys())}")
    for name, expected in contents.items():
        if present[name].read_bytes() != expected:
            raise LibraryError(f"{name} differs from {revision or 'reviewed library'}")


@_io
def validate_current(root: Path, product: Path) -> str | None:
    """Verify the existing installation against its commit, allowing an empty product."""
    revision, dependencies = _record(product)
    _verify_files(product, revision, _pinned_selection(root, revision, dependencies))
    return revision


def _write(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    output = tempfile.NamedTemporaryFile(dir=path.parent, delete=False)
    try:
        with output:
            output.write(data)
        os.replace(output.name, path)
    finally:
        Path(output.name).unlink(missing_ok=True)


def _replace(product, contents, record, *, restoring=False, interrupted=(), checkpoint=None):
    _, dependencies = _record(product)
    managed = {_destination(p) for p in dependencies}
    present = dict(_walk(product, VENDOR))
    managed.update(present.keys() & set(interrupted))
    _check_case(managed | contents.keys())
    for name in present.keys() - managed:
        if restoring or name not in contents or present[name].read_bytes() != contents[name]:
            raise LibraryError(f"Unmanaged product file {name}")
    if checkpoint:
        expected = {name: sha256(data).hexdigest() for name, data in contents.items()}
        expected[RECORD] = sha256(record.encode()).hexdigest()
        checkpoint(expected)
    for name, data in contents.items():
        if name not in present or present[name].read_bytes() != data:
            _write(_path(product, name), data)
    for name in managed - contents.keys():
        _path(product, name).unlink(missing_ok=True)
    path = _path(product, RECORD)
    if record is None:
        path.unlink(missing_ok=True)
    else:
        _write(path, record.encode())


@_io
def integrate(root: Path, product: Path, task: str, revision: str | None, files: list[str],
              *, checkpoint=None) -> None:
    """Replace a complete managed selection, leaving unrelated product files untouched."""
    contents, dependencies = _selection(root, revision, files)
    _replace(product, contents, _render(task, revision, dependencies), checkpoint=checkpoint)


@_io
def restore(root: Path, product: Path, original_record: str | None, *, interrupted=(), saved=None) -> None:
    """Undo a withdrawn adoption using the saved record and its immutable sources."""
    contents = {}
    if original_record is not None:
        revision, dependencies = _parse_record(RECORD, original_record.replace("\r\n", "\n"))
        if saved is None:
            contents = _pinned_selection(root, revision, dependencies)
        else:
            if not revision or saved.keys() != {_destination(p) for p in dependencies}:
                raise LibraryError("Backup does not match the original record")
            contents = saved
    _replace(product, contents, original_record, restoring=True, interrupted=interrupted)


def _verify(root, product, task, revision, files, *, publishing=False):
    contents, dependencies = _selection(root, revision, files)
    path = _path(product, RECORD)
    record = _render(task, revision, dependencies)
    actual = path.read_text(encoding="utf-8")
    if actual != record and not (publishing and actual == _render(task, None, dependencies)):
        raise LibraryError(f"Integration record does not match reviewed selection: {path}")
    _verify_files(product, revision, contents)
    return record


@_io
def verify(root: Path, product: Path, task: str, revision: str | None, files: list[str]) -> None:
    """Reconstruct provenance and reject any missing, extra, mixed or locally patched file."""
    _verify(root, product, task, revision, files)


@_io
def finalize(root: Path, product: Path, task: str, revision: str, files: list[str]) -> None:
    """Bind reviewed files to the confirmed Olivia commit, including after an interrupted push."""
    if not revision:
        raise LibraryError("Cannot finalize a pending revision")
    record = _verify(root, product, task, revision, files, publishing=True)
    path = _path(product, RECORD)
    if path.read_text(encoding="utf-8") != record:
        _write(path, record.encode())
