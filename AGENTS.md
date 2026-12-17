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
For a compact map of tracked engine and game files, run `.\script\context.ps1`.
Pass a path fragment to narrow the output, e.g. `.\script\context.ps1 gpu`.

## Repository layout

- `engine/include/` contains engine headers and `engine/src/` contains implementations.
- `games/sandbox/` contains the sandbox application.
- The project uses CMake, C++20, SDL3, and Vulkan through volk.
- Follow `.clang-format` when editing C++ files.
