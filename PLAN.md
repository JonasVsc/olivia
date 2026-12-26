# Olivia implementation plan

## Current handoff

The [task index](AGENTS.md) now directs coding work to the [general principles](docs/conventions/coding-principles.md) and C work to the additional [C23 conventions](docs/conventions/languages/c23.md).

The repository path scan passed. A separate check verified the local links and heading anchors in the index, both guides, and this plan. The [verifier](docs/decisions/verification-stack.md#windows-setup) currently checks paths only.

## Next task

Implement same-file and cross-file Markdown heading checks. Cover the [heading rename and duplicate anchor cases](docs/specs/documentation-verification.md#acceptance-cases) in CTest. Keep file-only links valid after a rename and report a missing file only once per link.

## Later iteration

Add the complete verifier to the [factory workflow](docs/workflows/factory-workflow.md) before commit and push.

