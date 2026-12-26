# Olivia implementation plan

## Current handoff

[One factory iteration](docs/specs/iteration.md) now defines the publication outcome. Use the [publication command](docs/workflows/factory-workflow.md#commit-and-push) with the independent reviewer’s approval line. It checks the reviewed base and tree, publishes one commit, and supports a push-only retry. The agent still obtains the verdict and runs the task’s checks.

Before the fix, Git accepted an unreviewed handoff edit at both commit and push. All nine CTest scenarios now pass, including [stale approval, failed verification and retry](tests/iteration.cmake) against a local remote. The build, repository scan and both Clang checks passed.

## Next task

Run the build and tests against the staged tree before requesting review. Start with a regression where a working-only repair hides a failing staged test. Keep the working checkout and index intact.

