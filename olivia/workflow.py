"""Olivia's durable state machine. Nothing in the handoff carries session history."""

import hashlib
import json
from pathlib import Path
import re
from uuid import uuid4

from . import graph, library, publication
from .storage import (WorkflowError, encode, exclusive, git, limits, load_status,
                      local_path, managed_files, repository, require, snapshot, status_text, write)

ROLES = {
    "plan": "planner", "implement": "programmer", "review": "reviewer",
    "assess": "specialist", "library-plan": "specialist",
    "library": "programmer", "library-review": "reviewer",
    "integrate": "programmer", "integration-review": "reviewer",
    "document": "documentation", "publish": "documentation",
}
REVIEWS = {"implement": "review", "library": "library-review", "integrate": "integration-review"}
CORRECTIONS = {review: work for work, review in REVIEWS.items()}
APPROVALS = {"plan": "implement", "library-plan": "library", "document": "publish"}
CLOSED = {"complete", "cancelled"}


def _nonempty(value):
    return isinstance(value, str) and bool(value.strip())


def _issues(items):
    require(isinstance(items, list) and items and all(map(_nonempty, items)),
            "Supply stable issue IDs as a nonempty list of strings")
    return sorted(set(items))


def _selection(files):
    require(isinstance(files, list) and files and all(
        _nonempty(f) and f.startswith("stdlib/") and f.endswith((".c", ".h"))
        and "\\" not in f and ".." not in f.split("/") for f in files),
        "List the required stdlib/*.c and stdlib/*.h source paths")
    return sorted(set(files))


class Project:
    def __init__(self, product):
        self.product = repository(product)
        self.meta = Path(git(self.product, "rev-parse", "--absolute-git-dir")) / "olivia"
        self.config = self.meta / "project.json"

    @classmethod
    def setup(cls, product, root, runner=None):
        project = cls(product)
        project.root = repository(root)
        require(not project.root.is_relative_to(project.product)
                and not project.product.is_relative_to(project.root)
                and git(project.root, "rev-parse", "--path-format=absolute", "--git-common-dir")
                != git(project.product, "rev-parse", "--path-format=absolute", "--git-common-dir"),
                "Use two independent Git repositories")
        project.runner = runner
        project.validate(library.pinned(project.product), force=True)
        write(project.config, encode({"root": str(project.root), "runner": runner}))
        return project

    @classmethod
    def open(cls, product):
        project = cls(product)
        require(project.config.exists(), "Run setup in the product repository first")
        config = json.loads(project.config.read_text(encoding="utf-8"))
        project.root, project.runner = Path(config["root"]), config["runner"]
        return project

    def validate(self, revision, force=False):
        return graph.validate(self.root, revision, self.meta / f"graph-{revision or 'live'}.json",
                              force=force, production=True)

    def start(self, prompt):
        require(_nonempty(prompt), "Provide the original request")
        revision = library.pinned(self.product)
        record = local_path(self.product, library.RECORD)
        code = uuid4().hex
        state = dict(id=code, stage="plan", mode="ready", last=None, resume=None, blocker=None,
                     extra=None, counters={}, triggers=[], history=[], artifacts={}, approvals={},
                     limits=limits(self.product), revision=revision, original_revision=revision,
                     original_record=record.read_bytes().decode("utf-8") if revision else None,
                     selection=None, proposal=None, changed=False, inputs=[],
                     original=managed_files(self.product, library.RECORD, library.VENDOR),
                     resetting={}, session=None, snapshots={}, hashes={}, journal={}, frozen=False)
        task = Task(self, state)
        blocker = None
        try:
            task.check()
        except (OSError, ValueError) as exc:
            # Keep the initial request even if the pinned checkout is offline.
            state["verify_on_resume"] = True
            blocker = str(exc)
        else:
            task.verify_baseline()
        task.directory.mkdir(parents=True)
        task.record("prompt", prompt, exact=True)
        if blocker is not None:
            task.hold(blocker)
        else:
            task.save()
        return task

    def load(self, code):
        require(re.fullmatch("[0-9a-f]{32}", code), "Invalid task ID")
        receipt = self.meta / f"{code}.json"
        if receipt.exists():
            state = json.loads(receipt.read_text(encoding="utf-8"))
        else:
            state = load_status(local_path(self.product, f".olivia/tasks/{code}/status.md"))
            if state["frozen"]:
                # A checkout may contain a pre-push snapshot but no machine-local journal.
                if state.get("sealed"):
                    path = local_path(self.product, f".olivia/tasks/{code}/status.md")
                    state["status_hash"] = hashlib.sha256(path.read_bytes().replace(b"\r\n", b"\n")).hexdigest()
                state.update(mode="held", resume="ready", blocker="Check publication receipt")
        require(state["id"] == code, "Task identity mismatch")
        return Task(self, state)


class Task:
    def __init__(self, project, state):
        self.project = project
        self.product, self.root = project.product, project.root
        self.state = state
        self.directory = local_path(self.product, ".olivia/tasks/" + state["id"])

    def save(self):
        s = self.state
        if s["frozen"]:
            write(self.project.meta / (s["id"] + ".json"), encode(s))
        if not s.get("sealed"):
            write(local_path(self.directory, "status.md"), status_text(s))

    def record(self, key, body, *, exact=False):
        name = "prompt.md" if exact else f"{len(self.state['history']) + 1:04}-{key}.md"
        path = local_path(self.directory, name)
        # A stage can be interrupted between writing its report and checkpointing.
        if path.exists():
            name = f"{key}-{uuid4().hex}.md"
            path = self.directory / name
        write(path, body)
        self.state["artifacts"][key] = name
        self.state["hashes"][name] = hashlib.sha256(path.read_bytes()).hexdigest()
        return name

    def file(self, name):
        require(Path(name).name == name and name.endswith(".md"), "Unsafe handoff")
        path = local_path(self.directory, name)
        data = path.read_bytes()
        expected = self.state["hashes"].get(name)
        if self.state.get("sealed") and hashlib.sha256(data).hexdigest() != expected:
            data = data.replace(b"\r\n", b"\n")
        require(expected == hashlib.sha256(data).hexdigest(),
                f"Task record changed since creation: {name}")
        return path

    def verify_baseline(self):
        require(library.validate_current(self.root, self.product) == self.state["original_revision"],
                "Product library revision changed before planning")
        self._verify()

    def check(self, force=False):
        s = self.state
        self.project.validate(s["revision"], force)
        if s.get("verify_on_resume"):
            self.verify_baseline()
            del s["verify_on_resume"]
        if s["stage"] == "plan" and s.get("adoption") and s["mode"] in {"decision", "held"}:
            self.project.validate(s["adoption"]["revision"], force)
        if s["changed"] and s.get("prior_revision"):
            self.project.validate(s["prior_revision"], force)

    def hold(self, reason="Interrupted. Confirm to resume."):
        s = self.state
        require(s["mode"] not in CLOSED, "Task has ended")
        if s["mode"] != "held":
            s["resume"] = "ready" if s["mode"] == "running" else s["mode"]
        if s.get("sealed") and publication.product_uncommitted(self.product, s["journal"]):
            s["sealed"] = False
            s.pop("status_hash", None)
        s.update(mode="held", session=None, blocker=reason)
        self.save()

    def confirm(self):
        s = self.state
        require(s["mode"] == "held", "Inspect the interrupted task before confirming")
        try:
            self.check(force=True)
        except (OSError, ValueError) as exc:
            self.hold(str(exc))
            raise
        s.update(mode=s["resume"], resume=None, blocker=None)
        s["history"].append("Resumption confirmed")
        self.save()

    def _next(self, stage, *inputs):
        self.state.update(stage=stage, inputs=list(dict.fromkeys(inputs)), mode="ready",
                          session=None, blocker=None)

    def _plans(self, library_work=False):
        approvals = self.state["approvals"]
        plans = [approvals["plan"]]
        if library_work:
            plans.append(approvals["library-plan"])
        return plans

    def _work(self, stage, finding=None):
        inputs = self._plans(stage != "implement")
        if stage == "integrate":
            inputs.append(self.state["approvals"]["library-review"])
        if finding:
            inputs.append(finding)
        self._next(stage, *inputs)

    def _identity(self, stage, code_only=False):
        if stage == "library-review":
            return snapshot(self.root, library=True, code_only=code_only)
        return snapshot(self.product, code_only=code_only)

    def _verify(self):
        s = self.state
        if s["selection"]:
            library.verify(self.root, self.product, s["id"], s["revision"], s["selection"])
        else:
            require(managed_files(self.product, library.RECORD, library.VENDOR) == s["original"],
                    "Unapproved change to the product library integration")

    def _check_installation(self):
        s = self.state
        current = managed_files(self.product, library.RECORD, library.VENDOR)
        before = s.get("installed", s["original"])
        if "installing" in s or s.get("restoring"):
            # A crash can leave a mixture of old and intended bytes.
            allowed = [before, s.get("installing", {})]
            if s.get("restoring"):
                allowed.append(s["original"])
            require(all(any(version.get(name) == digest for version in allowed)
                        for name, digest in current.items()), "Managed files changed during integration")
        else:
            require(current == before, "Managed files changed before integration")
        return current

    def _original_files(self, *, cache=False):
        """Retain verified originals locally so cancellation also works offline."""
        files = {}
        for name, digest in self.state["original"].items():
            if name == library.RECORD:
                continue
            backup = local_path(self.project.meta, "originals/" + digest)
            if cache:
                data = local_path(self.product, name).read_bytes()
                require(hashlib.sha256(data).hexdigest() == digest, "Managed files changed before backup")
                write(backup, data.decode("utf-8"))
            elif not backup.exists():
                return None  # A moved checkout can still recover from the pinned commit.
            data = backup.read_bytes()
            require(hashlib.sha256(data).hexdigest() == digest, "Invalid original library backup")
            files[name] = data
        return files

    def _restore_integration(self):
        """Undo only copies installed by this task. Never overwrite an independent edit."""
        s = self.state
        if "installed" in s or "installing" in s:
            current = self._check_installation()
            if current != s["original"]:
                s["restoring"] = True
                self.save()
                library.restore(self.root, self.product, s["original_record"],
                                interrupted=current, saved=self._original_files())
                require(managed_files(self.product, library.RECORD, library.VENDOR) == s["original"],
                        "Could not restore the original integration")
            s.pop("installed", None)
            s.pop("installing", None)
            s.pop("restoring", None)

    def _checkpoint_install(self, expected):
        self._check_installation()
        if not ("installed" in self.state or "installing" in self.state):
            self._original_files(cache=True)
        self.state["installing"] = expected
        self.save()

    def _protect_library(self, stage):
        s = self.state
        current = managed_files(self.root, "stdlib")
        require(s.setdefault("protected_library", current) == current,
                f"Unapproved library modification during {stage}")

    def _guard(self, stage):
        s = self.state
        self.check()
        if stage in CORRECTIONS:
            require(s["candidate"] == self._identity(stage), "Candidate changed before review")
        if stage not in {"document", "publish", "library"}:
            self._protect_library(stage)
        if stage in {"integrate", "integration-review"}:
            require(s["snapshots"]["library-review"] == self._identity("library-review", True),
                    "Library differs from the reviewed revision")
        if stage in {"implement", "integrate"} and s["selection"]:
            self._check_installation()
            library.integrate(self.root, self.product, s["id"], s["revision"], s["selection"],
                              checkpoint=self._checkpoint_install)
            s["installed"] = s.pop("installing")
        if stage in {"review", "assess", "document"} or (
                stage == "integration-review" and not s.get("integration_failed")):
            self._verify()
        if stage in {"assess", "library-plan", "document", "publish"}:
            self._check_approved_code()
        if stage == "publish":
            self._publication_candidate()

    def _check_approved_code(self):
        if self.state.get("sealed"):
            # Recovery verifies the recorded commit, even after the checkout advances.
            return
        for review, digest in self.state["snapshots"].items():
            if review == "library-review" and self.state["journal"].get("olivia", {}).get("commit"):
                continue
            require(digest == self._identity(review, True),
                    f"Implementation changed after {review}. Restore the reviewed files.")

    def _publication_candidate(self, *, creating=False):
        s = self.state
        if s.get("sealed") and not creating:
            return
        for name in s["hashes"]:
            self.file(name)
        if not s["selection"]:
            self._verify()
        require(s["delivery"] == snapshot(self.product),
                "Product differs from the document version presented for approval")
        if s["changed"] and not s["journal"].get("olivia", {}).get("commit"):
            require(s["delivery_library"] == snapshot(self.root, library=True),
                    "Olivia differs from the document version presented for approval")

    def dispatch(self):
        s = self.state
        require(s["mode"] == "ready", f"No invocation allowed while {s['mode']}")
        stage = s["stage"]
        try:
            self._guard(stage)
            if stage == "plan" and not s["inputs"]:
                task_input = self.file(s["artifacts"]["prompt"]).read_bytes().decode("utf-8")
            else:
                task_input = [str(self.file(name)) for name in s["inputs"]]
            self.check()
        except (OSError, ValueError) as exc:
            self.hold(str(exc))
            raise
        s.update(mode="running", session=uuid4().hex)
        self.save()
        return {
            "session": s["session"],
            "startup": {"olivia": str(self.root), "product": str(self.product),
                        "role": ROLES[stage], "stage": stage,
                        "revision": s.get("prior_revision") if s["changed"] else s["revision"],
                        "instruction": "Read AGENTS.md at the Olivia root first. Follow your role guide."},
            "input": task_input,
        }

    def _accept(self, stage, response):
        """Screen incomplete agent results before changing state or creating history."""
        require(isinstance(response, dict) and _nonempty(response.get("report")),
                "A Markdown report is required")
        outcome = response.get("outcome")
        if stage in REVIEWS:
            valid = ("passed", "failed", "scope")
        elif stage in CORRECTIONS:
            valid = ("approved", "rejected", "scope")
        elif stage == "assess":
            valid = ("none", "proposal")
        elif stage == "publish":
            valid = ("publish",)
        else:
            valid = ("ready",)
        require(outcome in valid, f"{stage} expects one of {valid}")
        if stage == "integration-review" and self.state.get("integration_failed"):
            require(outcome != "approved", "Failed integration tests require diagnosis and correction")
        if outcome in ("passed", "failed"):
            require(_nonempty(response.get("tests")), "Supply test commands and outcomes")
        if outcome in ("failed", "rejected"):
            _issues(response.get("issues"))
            if stage == "integration-review":
                require(response.get("target") in {"product", "library"}, "Identify defect location")
        if outcome == "scope":
            require(response.get("target") in ({"product", "library"} if self.state["changed"]
                                                else {"product"}), "Identify plan to revise")
        if stage == "library-plan" or outcome == "proposal":
            _selection(response.get("files"))
            for key in ("replaces", "dependencies", "impact"):
                require(_nonempty(response.get(key)), f"Library proposal needs {key}")
        if stage == "plan" and "adoption" in response:
            require(not self.state["changed"], "Revise the active extraction plan for adoption changes")
            adoption = response["adoption"]
            require(isinstance(adoption, dict) and isinstance(adoption.get("revision"), str)
                    and re.fullmatch("[a-f0-9]{40}|[a-f0-9]{64}", adoption["revision"]),
                    "Name the exact Olivia source commit")
            _selection(adoption.get("files"))
            self.project.validate(adoption["revision"])

    def finish(self, session, response):
        s = self.state
        require(s["mode"] == "running" and session == s["session"], "Stale session")
        stage = s["stage"]
        try:
            self.check()
            self._accept(stage, response)
        except WorkflowError:
            raise
        except (ValueError, OSError) as exc:
            self.hold(str(exc))
            raise
        try:
            if stage not in {"document", "publish", "library"}:
                self._protect_library(stage)
            if stage in CORRECTIONS:
                require(s["candidate"] == self._identity(stage), "Candidate changed during review")
            if stage in {"assess", "library-plan", "document", "publish"}:
                self._check_approved_code()
            if stage == "publish":
                self._publication_candidate()
                self._publish(response)
                return
            self._complete(stage, response)
            s.pop("protected_library", None)
        except (ValueError, OSError, RuntimeError) as exc:
            self.hold(str(exc))
            raise
        self.save()

    def _complete(self, stage, response):
        s = self.state
        outcome = response["outcome"]
        if outcome in {"approved", "passed"}:
            if stage in {"library", "library-review"}:
                library.check_sources(self.root)
            else:
                self._verify()
        if stage in REVIEWS and (outcome == "passed" or (stage == "integrate" and outcome == "failed")):
            s["candidate"] = self._identity(REVIEWS[stage])
        if outcome == "proposal":
            stage = "library-plan"
        body = f"# {stage} · {outcome}\n\n{response['report']}\n"
        if stage == "library-plan":
            body += f"\nOriginating product: {self.product}\n"
        details = {k: v for k, v in response.items() if k not in {"report", "outcome"}}
        if details:
            body += "\n" + encode(details) + "\n"
        report = self.record(stage, body)
        s["history"].append(f"{stage} {outcome} ({report})")
        s.update(last=stage, session=None)
        if outcome == "scope":
            self._replan(response["target"], report)
        elif stage == "integrate" and outcome == "failed":
            # Route the failed test evidence for diagnosis. Only the independent
            # rejection counts this round and decides which code needs correction.
            s["integration_failed"] = True
            self._next("integration-review", *self._plans(True), report)
        elif outcome in {"failed", "rejected"}:
            work = CORRECTIONS.get(stage, stage)
            if stage == "integration-review" and response["target"] == "library":
                work = "library"
                s["approvals"].pop("library-review", None)
                s["snapshots"].pop("library-review", None)
            self._work(work, report)
            self._reject(stage, _issues(response["issues"]))
        elif stage in APPROVALS:
            if stage == "document":
                self.record("delivery", "# Delivery\n\n" + "\n".join(s["history"]) + "\n\n" + body)
            if stage == "plan":
                s["adoption"] = response.get("adoption")
            elif stage == "library-plan":
                s["proposal"] = _selection(response["files"])
            else:
                s["delivery"] = snapshot(self.product)
                if s["changed"]:
                    s["delivery_library"] = snapshot(self.root, library=True)
                    s["required_library"] = managed_files(self.root, "stdlib")
            s.update(stage=stage, mode="decision", inputs=[report])
        elif stage in REVIEWS:
            self._reset(stage)
            review = REVIEWS[stage]
            if stage == "integrate":
                s["integration_failed"] = False
            self._next(review, *self._plans(stage != "implement"), report)
        elif stage in CORRECTIONS:
            self._reset(stage)
            s["approvals"][stage] = report
            s["snapshots"][stage] = self._identity(stage, True)
            if stage == "review":
                self._next("assess", *self._plans(), s["artifacts"]["implement"], report)
            elif stage == "library-review":
                s["snapshots"].pop("review", None)
                self._work("integrate")
            else:
                self._documentation(report)
        else:
            self._documentation(s["approvals"]["review"])

    def _documentation(self, review):
        s = self.state
        self._next("document", *self._plans(s["changed"]), review,
                   s["artifacts"]["integrate" if s["changed"] else "implement"])

    def _reset(self, stage):
        s = self.state
        if stage in s["counters"]:
            s["counters"][stage] = {"rejections": 0, "issues": {}}
        if s["extra"] == stage:
            s["extra"] = None

    def _reject(self, stage, issues):
        """An attempt contributes once per issue. Absence on reassessment ends a streak."""
        s = self.state
        old = s["counters"].get(stage, {"rejections": 0, "issues": {}})
        counts = {key: old["issues"].get(key, 0) + 1 for key in set(issues)}
        count = old["rejections"] + 1
        s["counters"][stage] = {"rejections": count, "issues": counts}
        triggers = []
        if count >= s["limits"]["Stage"]:
            triggers.append(f"{stage}: {count} consecutive rejections")
        for key, n in counts.items():
            if n >= s["limits"]["Issue"]:
                triggers.append(f"{stage}: {key} unresolved after {n} attempts")
        if s["extra"]:
            if not triggers:
                triggers.append(f"Extra attempt for {s['extra']} unsuccessful")
            s["extra"] = None
        if triggers:
            s.update(triggers=triggers, limited=stage, after_limit=s["mode"], mode="limit")

    def _replan(self, target, feedback):
        s = self.state
        key = "plan" if target == "product" else "library-plan"
        prior = s["artifacts"][key]
        if target == "product":
            self._next(key, s["artifacts"]["prompt"], prior, feedback)
        else:
            self._next(key, s["approvals"]["plan"], prior, feedback)

    def _approve(self, stage):
        s = self.state
        report = s["artifacts"][stage]
        self.file(report)
        if stage == "document":
            self._publication_candidate()
        if stage == "plan" and not s["changed"] and not s["adoption"] and s["selection"]:
            self._restore_integration()
            s.update(revision=s["original_revision"], selection=None)
        s["approvals"][stage] = report
        self._reset(stage)
        for affected in s["resetting"].pop(stage, []):
            self._reset(affected)
        if stage == "plan":
            if s["changed"]:
                # A revised product scope still needs the approved extraction and its gates.
                s["snapshots"].pop("integration-review", None)
                s["approvals"].pop("integration-review", None)
                self._work("integrate" if "library-review" in s["approvals"] else "library")
                return
            s["snapshots"].clear()
            s["approvals"] = {"plan": report}
            if s["adoption"]:
                s["revision"] = s["adoption"]["revision"]
                s["selection"] = _selection(s["adoption"]["files"])
            self._work("implement")
        elif stage == "library-plan":
            if not s["changed"]:
                s["prior_revision"] = s["revision"]
            s.update(changed=True, selection=s["proposal"], revision=None)
            for name in ("library-review", "integration-review"):
                s["snapshots"].pop(name, None)
                s["approvals"].pop(name, None)
            self._work("library")
        else:
            self._next("publish", report, s["artifacts"]["delivery"])

    def _revise(self, stage, feedback):
        s = self.state
        if stage in {"plan", "library-plan"}:
            self._replan("product" if stage == "plan" else "library", feedback)
        else:
            self._next(stage, *self._plans(s["changed"]), s["artifacts"][stage], feedback)

    def decide(self, action, feedback="", issues=None):
        s = self.state
        stage, mode = s["stage"], s["mode"]
        require(isinstance(feedback, str), "Feedback must be text")
        allowed = {"decision": {"approve", "changes"}, "feedback": {"feedback"},
                   "limit": {"continue", "instruct", "replan"}}
        require(action in allowed.get(mode, set()) or
                (action == "cancel" and mode not in CLOSED and not s["frozen"]),
                f"Cannot {action} during {stage} ({mode})")
        if action in {"feedback", "instruct"}:
            require(_nonempty(feedback), "Explain the required changes")
        if issues is not None:
            issues = _issues(issues)
        if action != "cancel":
            try:
                self.check()
            except (OSError, ValueError) as exc:
                self.hold(str(exc))
                raise
        version = s["artifacts"].get(stage, "-")
        note = f"{action} for {stage} ({version})"
        if action == "approve":
            self._approve(stage)
        elif action == "cancel":
            try:
                self._restore_integration()
            except (OSError, ValueError) as exc:
                # Cancellation is unconditional, but a changed copy must be preserved.
                s["blocker"] = f"Could not restore the original integration: {exc}"
            s.update(mode="cancelled", session=None)
        elif action in {"changes", "feedback"}:
            if _nonempty(feedback):
                self._revise(stage, self.record("feedback", feedback))
            else:
                s.update(mode="feedback")
            if action == "changes":
                self._reject(stage, issues or ([feedback.strip()] if feedback.strip() else []))
        else:
            affected = s["limited"]
            s.update(mode=s["after_limit"], triggers=[])
            if action == "continue":
                s["extra"] = affected
            elif action == "instruct":
                self._reset(affected)
                path = self.record("instructions", feedback)
                if s["mode"] == "feedback":
                    self._revise(stage, path)
                elif stage in {"plan", "library-plan"}:
                    previous = self.file(s["inputs"][-1]).read_text(encoding="utf-8")
                    s["inputs"][-1] = self.record("feedback", previous + "\n\n" + feedback)
                else:
                    s["inputs"].append(path)
            else:
                target = "library" if stage in {"library", "library-review", "library-plan"} else "product"
                key = "library-plan" if target == "library" else "plan"
                s["resetting"].setdefault(key, []).append(affected)
                reason = feedback or f"Revise the scope due to repeated difficulties at {affected}."
                self._replan(target, self.record("feedback", reason))
        decision = self.record("decision", f"# {note}\n\n{feedback}\n")
        s["history"].append(f"{note} ({decision})")
        self.save()

    def _publish(self, response):
        """Only an approved documentation session can enter the Git adapter."""
        s = self.state
        require("document" in s["approvals"] and ROLES[s["stage"]] == "documentation",
                "Documentation approval required")
        if not s.get("sealed"):
            s["history"].append("Documentation agent authorized final publication")
            self.record("publication", response["report"])
            s["frozen"] = True
            # Keep a machine-local receipt throughout. Until the product is about
            # to be committed the Markdown status still records every blocker.
            self.save()

        def finalize(commit):
            self._publication_candidate(creating=True)
            if s["selection"]:
                library.finalize(self.root, self.product, s["id"],
                                 commit or s["revision"], s["selection"])
            s["required_product"] = managed_files(self.product, library.RECORD, library.VENDOR)
            records = managed_files(self.directory, ".")
            records.pop("status.md", None)
            records.update(s["hashes"])
            prefix = self.directory.relative_to(self.product).as_posix()
            s["required_product"].update({f"{prefix}/{name}": digest for name, digest in records.items()})
            # Include both the original delivery marker and any confirmed Olivia hash.
            # A new checkout can recover even without the machine-local receipt.
            s["sealed"] = True
            s["journal"]["product"].pop("staged", None)
            seal_status()
            self.save()

        def seal_status():
            s.pop("status_hash", None)
            status = status_text(s)
            write(local_path(self.directory, "status.md"), status)
            s["status_hash"] = hashlib.sha256(status.encode()).hexdigest()

        def save_journal():
            entry = s["journal"]["product"]
            if s.get("sealed") and not entry["commit"] and entry.get("staged"):
                seal_status()
            self.save()

        def required(name):
            if not s["journal"][name]["commit"]:
                self._publication_candidate(creating=True)
            if name == "olivia":
                return s["required_library"]
            status = (self.directory / "status.md").relative_to(self.product).as_posix()
            return {**s["required_product"], status: s["status_hash"]}

        with exclusive(self.project.meta / "publication.lock"):
            publication.publish(self.root, self.product, s["id"], s["changed"], s["journal"],
                                save_journal, self.check, finalize, required=required)
        s.update(mode="complete", session=None, last="publish")
        s["history"].append("All required pushes confirmed")
        self.save()
