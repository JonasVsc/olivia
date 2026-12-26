# Olivia implementation plan

## Current handoff

The [factory workflow](docs/workflows/factory-workflow.md#independent-review) now requires independent approval of the exact base commit and staged tree before commit and push. Its [recurring mistake guidance](docs/workflows/factory-workflow.md#learn-from-recurring-mistakes) covers when to reuse, improve, or create a standard library module and how to catch the failure automatically.

The repository path scan passed. A separate check verified the local links and heading anchors in both workflow guides and this plan. The [C23 verifier](docs/decisions/verification-stack.md#windows-setup) currently checks paths only.

## Next task

Implement same-file and cross-file Markdown heading checks. Cover the [heading rename and duplicate anchor cases](docs/specs/documentation-verification.md#acceptance-cases) in CTest. Keep file-only links valid after a rename and report a missing file only once per link.

## Later iteration

Add the complete verifier to the [factory workflow](docs/workflows/factory-workflow.md) before commit and push.

