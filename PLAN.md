# Olivia implementation plan

## Current handoff

The [stack decision](docs/decisions/verification-stack.md) selects C17, Clang, CMake, Ninja, CTest, and cmark for [documentation verification](docs/specs/documentation-verification.md). The repository now includes formatting and static analysis settings. The CLI is still pending.

Temporary Windows prototypes confirmed that C had the shortest edit-to-test cycle. Checked cmark source positions and code exclusion. Verified that both Clang checks rejected violations and passed after fixes. The C probe also passed under AddressSanitizer.

## Next task

Implement local path verification for `olivia verify`. Create the CMake target with the pinned cmark dependency, ignore build output, and register the [two-file example](docs/specs/documentation-verification.md#acceptance-cases) with CTest. The original files should pass. Deleting the guide should fail with both missing targets at `README.md` lines 2 and 3. Restoring it without staging should pass again.

## Later iterations

1. Add heading checks and cover the remaining acceptance cases.
2. Run the verifier on Olivia itself and add it to the [factory workflow](docs/workflows/factory-workflow.md) before commit and push.

