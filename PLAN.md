# Olivia implementation plan

## Current handoff

The [factory workflow](docs/workflows/factory-workflow.md#run-one-iteration) now uses [test-driven development](docs/conventions/coding-principles.md#test-driven-development) for new behavior and bug fixes. Each of the five [verifier scenarios](tests/verify.cmake) documents its setup, expected result, and purpose.

Only test comments changed in the suite. All five CTest scenarios passed, along with the repository path scan and a separate check of local links and heading anchors.

## Next task

Implement same-file and cross-file Markdown heading checks. Cover the [heading rename and duplicate anchor cases](docs/specs/documentation-verification.md#acceptance-cases) in CTest. Keep file-only links valid after a rename and report a missing file only once per link.

When enabling heading checks, add `# Home` to the `paths` scenario’s `Home.md` fixture so its existing `#home` link stays valid. The missing image should remain the only failure in that scenario.

## Later iteration

Add the complete verifier to the [factory workflow](docs/workflows/factory-workflow.md) before commit and push.

