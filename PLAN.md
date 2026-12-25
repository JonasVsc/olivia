# Olivia implementation plan

## Current handoff

The [stack decision](docs/decisions/verification-stack.md) selects Rust 2024, pulldown-cmark 0.13.6, and Cargo’s built-in test runner for [documentation verification](docs/specs/documentation-verification.md).

An isolated Windows build and two offline tests confirmed link and image source ranges, line numbers, heading styles, and code exclusion. Preserve the source for diagnostics because the parser decodes some destinations. The repository has no CLI yet.

## Next task

Implement local path verification for `olivia verify`. Create the Cargo binary and lockfile, ignore build output, and test the [two-file example](docs/specs/documentation-verification.md#acceptance-cases). The original files should pass. Deleting the guide should fail with both missing targets at `README.md` lines 2 and 3. Restoring it without staging should pass again.

## Later iterations

1. Add heading checks and cover the remaining acceptance cases.
2. Run the verifier on Olivia itself and add it to the [factory workflow](docs/workflows/factory-workflow.md) before commit and push.

