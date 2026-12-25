# Olivia implementation plan

## Current handoff

The [stack decision](docs/decisions/verification-stack.md#language-standard) requires C23 for the [documentation verifier](docs/specs/documentation-verification.md) and its C tests. Keep cmark’s own language settings. The CLI is still pending.

An isolated Windows build exercised the CMake settings with Clang, CTest, clang-format, and clang-tidy. Compilation rejected a failed assertion, an invalid conversion from `nullptr` to `int`, and an ignored `[[nodiscard]]` result.

## Next task

Implement local path verification for `olivia verify`. Create the C23 `olivia` target with the pinned cmark dependency, ignore build output, and register the [two-file example](docs/specs/documentation-verification.md#acceptance-cases) with CTest. The original files should pass. Deleting the guide should fail with both missing targets at `README.md` lines 2 and 3. Restoring it without staging should pass again.

## Later iterations

1. Add heading checks and cover the remaining acceptance cases.
2. Run the verifier on Olivia itself and add it to the [factory workflow](docs/workflows/factory-workflow.md) before commit and push.

