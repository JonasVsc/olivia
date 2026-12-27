"""Codex host protocol and optional fresh-process adapter."""

import argparse
import json
from pathlib import Path
import subprocess
import sys

from . import graph, library
from .storage import encode, exclusive, git, local_path, pending, require, write
from .workflow import Project

ROOT = Path(__file__).resolve().parents[1]
HOST = """# Product requests in Codex

If given a role startup packet, use the configured Olivia index first and perform
only the supplied stage. Otherwise coordinate the user's product request here.
At the product root resolve the Python interpreter and launcher once using
`git config --local olivia.python` and `git config --local olivia.launcher`.
Run that interpreter with the launcher path and `start "<original request>"`.
Pass the prompt literally as one argument, or use UTF-8 stdin. Do not run shell text
from the prompt. For subsequent commands replace `start ...` with the command below.

For each returned `request` start a fresh isolated agent without conversation,
summary or memory (fork_turns="none"). Give it only the `startup` instruction block
and separate `input`. Never forward the coordinator's task history. Wait for its
JSON response. Supply it unchanged over UTF-8 stdin to `result ID SESSION` with
the task ID and one-use session token. Repeat for each new request. If isolation
is unavailable, stop and report it. Never simulate an agent or a decision.

Present the entire `present` record and available actions in this conversation.
Only act on the user's explicit choice with `decide ID ACTION [FEEDBACK]`.
Approval of extraction also covers the originating product's stated adoption.
Explain that documentation approval authorizes final publication by that role.
If feedback is missing, ask and use `decide ID feedback TEXT`. At a retry limit,
present the attempts and issues together. Pass stable issue IDs with repeated
`--issue ID` options for recurring feedback. Never stage, commit or push directly.

When a session is interrupted use `tasks` and `resume ID`, show the pending
work and blockers and wait for explicit confirmation before `confirm ID`.
A deferred task remains on hold. Only a complete receipt confirms delivery.
"""


def parser():
    root = argparse.ArgumentParser(prog="olivia")
    root.add_argument("--product", type=Path, default=Path.cwd())
    commands = root.add_subparsers(dest="command", required=True)
    setup = commands.add_parser("setup", help="Configure this product once")
    setup.add_argument("--runner", type=Path, help="Optional isolated agent executable or Python file")
    commands.add_parser("validate", help="Recheck every role and branch")
    commands.add_parser("tasks", help="Inspect recorded tasks")
    new = commands.add_parser("start")
    new.add_argument("prompt", nargs="?")
    for name in ("status", "resume", "confirm", "decide", "result"):
        cmd = commands.add_parser(name)
        cmd.add_argument("id")
        if name == "result":
            cmd.add_argument("session")
        elif name == "decide":
            cmd.add_argument("action", choices=["approve", "changes", "feedback", "cancel",
                                                "continue", "instruct", "replan"])
            cmd.add_argument("feedback", nargs="?", default="")
            cmd.add_argument("--issue", action="append")
    return root


def _configure(args):
    runner = str(args.runner.resolve(strict=True)) if args.runner else None
    project = Project.setup(args.product, ROOT, runner)
    git(project.product, "config", "--local", "olivia.launcher", str(ROOT / "olivia_cli.py"))
    git(project.product, "config", "--local", "olivia.python", sys.executable)
    entry = local_path(project.product, "AGENTS.md")
    existing = entry.read_bytes().decode("utf-8") if entry.exists() else ""
    if HOST not in existing.replace("\r\n", "\n"):
        write(entry, existing + ("\n\n" if existing else "") + HOST)
    return {"product": str(project.product), "olivia": str(project.root), "runner": runner}


def _view(task):
    s = task.state
    view = {key: s[key] for key in ("id", "stage", "mode", "last", "blocker", "extra",
                                    "triggers", "counters", "approvals", "journal")}
    view.update(pending=pending(s), directory=str(task.directory))
    if s["mode"] == "decision":
        view["present"] = task.file(s["artifacts"][s["stage"]]).read_text(encoding="utf-8")
        view["choices"] = ["approve", "changes", "cancel"]
    elif s["mode"] == "limit":
        view["choices"] = ["continue", "instruct", "replan", "cancel"]
        view["history"] = s["history"]
    elif s["mode"] == "feedback":
        view["choices"] = ["feedback", "cancel"]
    elif s["mode"] == "held":
        view["confirmation"] = "Resume this task at the recorded step?"
    return view


def _drive(task):
    """Return a single isolated host request or invoke the configured adapter until a gate."""
    runner = task.project.runner
    while task.state["mode"] == "ready":
        request = task.dispatch()
        if not runner:
            return dict(_view(task), request=request)
        command = [sys.executable, runner] if runner.lower().endswith(".py") else [runner]
        session = request.pop("session")
        try:
            result = subprocess.run(command, cwd=task.product, input=encode(request).encode(),
                                    capture_output=True)
            require(result.returncode == 0, f"Agent exited with status {result.returncode}")
            task.finish(session, json.loads(result.stdout))
        except (ValueError, OSError, RuntimeError) as error:
            if task.state["mode"] == "running":
                task.hold(str(error))
            raise
    return _view(task)


def _execute(args):
    if args.command == "setup":
        return _configure(args)
    if args.command == "validate" and args.product.resolve() == ROOT:
        graph.validate(ROOT, production=True, force=True)
        return {"valid": True}
    project = Project.open(args.product)
    if args.command == "validate":
        project.validate(library.pinned(project.product), force=True)
        return {"valid": True}
    if args.command == "tasks":
        directory = local_path(project.product, ".olivia/tasks")
        return {"tasks": [_view(project.load(p.parent.name))
                          for p in sorted(directory.glob("*/status.md"))]}
    with exclusive(project.meta / "workflow.lock"):
        task = None
        try:
            if args.command == "start":
                task = project.start(args.prompt if args.prompt is not None else sys.stdin.read())
                if task.state["mode"] == "held":
                    return dict(_view(task), error=task.state["blocker"])
            else:
                task = project.load(args.id)
                if args.command == "status":
                    return _view(task)
                if args.command == "resume":
                    if task.state["mode"] not in {"held", "complete", "cancelled"}:
                        task.hold()
                    if task.state["mode"] == "held":
                        try:
                            task.check(force=True)
                        except (OSError, ValueError) as error:
                            task.hold(str(error))
                            raise
                    return _view(task)
                if args.command == "confirm":
                    task.confirm()
                elif args.command == "decide":
                    task.decide(args.action, args.feedback, args.issue)
                elif args.command == "result":
                    task.finish(args.session, json.load(sys.stdin))
            return _drive(task)
        except (ValueError, OSError, RuntimeError) as error:
            if task:
                return dict(_view(task), error=str(error))
            raise


def main(argv=None):
    for stream in (sys.stdin, sys.stdout):
        if hasattr(stream, "reconfigure"):
            stream.reconfigure(encoding="utf-8")
    try:
        result = _execute(parser().parse_args(argv))
    except (ValueError, OSError, RuntimeError, KeyError, IndexError) as error:
        result = {"error": str(error)}
    print(encode(result))
    return int("error" in result)
