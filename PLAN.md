# Olivia implementation plan

## Current handoff

The [bounded agent run](docs/workflows/run.md) uses the same assessment, verification, review and publication process for Olivia and other repositories. [The new scenario](tests/run.cmake) first failed without the entry point. It now detects stale evidence despite a working repair, checks the destination, reports budget exhaustion and leaves local edits intact. Review caught an unintended master fallback in separate products. Reproduced it at assessment and push and restricted it to Olivia's own checkout. No blocker for the next task.

The [readiness demonstrations](docs/specs/factory-readiness.md#acceptance-demonstrations) remain open. Unit and integration tests with fixture verdicts do not establish readiness.

## Next task

Use the bounded run on Olivia to recover a reviewed commit after interruption before push. The original verdict currently lives only in the agent's context. Prove recovery from a fresh session without duplicate publication. Then exercise the remaining delivery, evolution, repair and stop cases against a disposable product.

