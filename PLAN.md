# Olivia implementation plan

## Current handoff

Two separate products exposed a [candidate verification](docs/workflows/factory-workflow.md#verify-the-candidate) gap. Native tests passed with a link to a working-only document. The isolated check issued a receipt even though the archive failed verification. Both publication hooks remained active.

The [regression](tests/iteration.cmake) reproduced the receipt. The shared checkout now verifies links before running native checks. Focused iteration and run tests passed. The first disposable game delivery and fresh offline play checks passed without factory write access. An authorized follow-up is paused with unfinished product changes and a private handoff in the product checkout.

## Next task

Confirm the published revision, replay the original failure and check the [shared run budget](docs/specs/product-development.md#continuous-improvement-across-repositories) before continuing the pending product. Keep both original starts and count work in both repositories. No known blocker. The [demonstration report](docs/specs/product-development.md#game-development-readiness) remains open.
