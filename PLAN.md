# Olivia implementation plan

## Current handoff

The [factory readiness criteria](docs/specs/factory-readiness.md) now define delivery, recovery and self-hosting demonstrations. Checked the criteria against [one iteration](docs/specs/iteration.md), rebuilt the verifier and verified local links and headings. No blocker for the next task.

The [publication command](docs/workflows/factory-workflow.md#commit-and-push) checks the reviewed base and tree. Isolated build and test verification, automatic reassessment, recovery and all readiness demonstrations remain open. Record evidence by requirement as the factory develops. Use disposable repositories and local remotes for the test product and failure cases.

## Next task

Run the build and tests against the staged tree before requesting review. Start with a regression where a working-only repair hides a failing staged test. Keep the working checkout and index intact.

