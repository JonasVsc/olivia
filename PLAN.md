# Olivia implementation plan

## Current handoff

The [bounded run](docs/workflows/run.md) on Olivia at `08009a0` selected [interrupted publication](docs/workflows/run.md#interrupted-publication). Before the change a fresh process lost the verdict after a local commit. [The regression](tests/iteration.cmake) now recovers that commit, blocks another destination and refuses a second retry. Corrected the PowerShell example after reproducing a split specification filename. No blocker for the next task.

## Readiness evidence still needed

| [Case](docs/specs/factory-readiness.md#acceptance-demonstrations) | Check |
| --- | --- |
| Self-hosting | Build the published recovery change in a fresh clone and rerun assessment. |
| Delivery | Start with a specification alone, complete successive iterations, verify every observation in a clean checkout and repeat without committing. |
| Evolution and maintenance | Extend the specification, then inject and detect a regression. Check the new and original behavior after each delivery. |
| Recovery | Demonstrate a failed candidate, invalid review, interruption between tasks and before push, and a bounded stop with remaining work. Use local remotes and real verdicts. |

## Next task

Confirm self-hosting, then use the same entry point on a disposable product. Record the [required evidence](docs/specs/factory-readiness.md#evidence) by requirement and revision.

