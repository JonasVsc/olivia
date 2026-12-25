# Olivia implementation plan

## Current handoff

The C23 [documentation verifier](docs/specs/documentation-verification.md) checks local Markdown links and images. Follow the [Windows setup](docs/decisions/verification-stack.md#windows-setup) and run `.\build\olivia.exe verify` at the repository root. It checks the path portion of links and rejects symbolic links and reparse points.

All five CTest scenarios passed on Windows in Debug and AddressSanitizer builds, including deletion and restoration without staging. Both Clang checks and the repository path scan passed.

## Next task

Implement same-file and cross-file Markdown heading checks. Cover the [heading rename and duplicate anchor cases](docs/specs/documentation-verification.md#acceptance-cases) in CTest. Keep file-only links valid after a rename and report a missing file only once per link.

## Later iteration

Add the complete verifier to the [factory workflow](docs/workflows/factory-workflow.md) before commit and push.

