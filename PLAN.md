# Olivia implementation plan

## Current handoff

The [candidate command](docs/workflows/factory-workflow.md#verify-the-candidate) checks the staged tree in isolation. Publication requires a successful check of the reviewed base and tree. Before the fix, a local repair hid a staged failure and [the regression](tests/iteration.cmake) published it to a disposable remote. The test now blocks it, preserves the working repair and permits a verified retry. All nine CTest scenarios passed. No blocker for the next task.

The [readiness demonstrations](docs/specs/factory-readiness.md#acceptance-demonstrations) remain open. Unit and integration tests with fixture verdicts do not establish readiness.

## Next task

Provide a common entry point for an agent to drive successive verified iterations in Olivia and a separate repository. Reassess requirements against fresh evidence, preserve unrelated edits and handle limits, blocked work and interrupted publication. Then demonstrate delivery, evolution, repair, recovery and self-hosting with independent reviewers.

