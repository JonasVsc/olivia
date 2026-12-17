# Olivia

These instructions apply throughout the repository.

## Workflow

1. Share a short plan before editing. Break the work into small, focused tasks.
2. Complete one task at a time. Keep unrelated changes out of scope.
3. Commit each completed task before moving on. Stage only your own changes
   and follow the repository's commit style, such as `refactor(gpu): simplify setup`.

Only perform a code review when the user explicitly requests one.
Only run tests when the user explicitly requests them.

## Proactive token savings

During every task, look for ways to reduce token usage. Whenever you spot an
opportunity, create or update notes in `docs/` or helpers in `script/` without
waiting for the user to ask. Capture reusable facts that took effort to find,
automate repeated commands, and condense verbose output. Prefer extending
existing files and keep additions smaller than the work they save.

## Agent scripts

The agent owns and maintains `script/` to reduce token usage. Reuse or extend
helpers for repeated tasks. Keep output concise and flag omitted results.
All scripts must run on Windows and Linux. Prefer Python 3's standard library.
For a compact map of tracked engine and game files, use Git and Python 3.7+.
Run `py -3 script/context.py` on Windows or `python3 script/context.py` on Linux.
Append a path fragment and optional folder limit, e.g. `gpu --limit 5`.

## Agent documentation

The agent owns `docs/` for agent use only. Start with [the architecture map](docs/architecture.md)
when locating code or tracing runtime behavior. Read only relevant notes and
check the source when details matter. Update affected notes in the same commit
as the code change. Keep notes short, replace stale facts, and avoid duplicating
source listings or session history to save tokens.

Use C++20 and follow `.clang-format` when editing C++ files.
