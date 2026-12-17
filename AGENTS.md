# Olivia

These instructions apply throughout the repository.

## Workflow

1. Share a short plan before editing. Break the work into small, focused tasks.
2. Complete one task at a time. Keep unrelated changes out of scope.
3. Commit each completed task before moving on. Stage only your own changes
   and follow the repository's commit style, such as `refactor(gpu): simplify setup`.

Only perform a code review when the user explicitly requests one.
Only run tests when the user explicitly requests them.

## Agent scripts

The agent owns and maintains `script/` to reduce token usage. Reuse or extend
helpers for repeated tasks. Keep output concise and flag omitted results.
All scripts must run on Windows and Linux. Prefer Python 3's standard library.
For a compact map of tracked engine and game files, use Git and Python 3.7+.
Run `py -3 script/context.py` on Windows or `python3 script/context.py` on Linux.
Append a path fragment and optional folder limit, e.g. `gpu --limit 5`.

## Repository layout

- `engine/include/` contains engine headers and `engine/src/` contains implementations.
- `games/sandbox/` contains the sandbox application.
- The project uses CMake, C++20, SDL3, and Vulkan through volk.
- Follow `.clang-format` when editing C++ files.
