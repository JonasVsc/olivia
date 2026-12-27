# Olivia implementation plan

## Current handoff

The [context routing plan](docs/plans/context-routing.md) is implemented on `refactor`. The root offers eight paths and the caller starts a fresh chat for each new outcome. `tools/run.cmake` defaults to status and returns the published specification or plan on request. Olivia's candidate checks now run `olivia context` separately from ordinary documentation verification.

All 11 tests passed in Debug and with AddressSanitizer. Formatting and static analysis passed. The [routing evidence](docs/reports/context-routing.md) records fresh-agent observations, the rejected temporary tree and the limits of static verification. Chat boundaries depend on the caller. No product work or publication was requested.

## Next task

Keep the reviewed change local to `refactor`. Await separate authorization before integration or publication. Keep the product run paused.

## Paused product run

The [isolated verification](docs/workflows/factory-workflow.md#verify-the-candidate) fix at `4d631b0` rejected the original broken trees in two products and accepted their repairs. On returning to the pending product, the run still showed zero iterations despite one confirmed factory publication.

The [run regression](tests/run.cmake) first ignored an unpublished peer change. The [paired assessment](docs/workflows/run.md#work-across-repositories) now checks both upstreams and counts both histories. Focused checks covered reconciliation, invalid inputs and the shared limit. The implementing agent still enforces that limit. Product work remains in its own checkout.

### Resume the product run

Confirm the published revision and resume in fresh context from the private product handoff with both original starts. Check preservation, fresh verification and independent review, then repeat the satisfied run. No known blocker. Finish the [demonstration report](docs/specs/product-development.md#game-development-readiness) separately from this bounded run.
