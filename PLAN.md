# Olivia implementation plan

## Current handoff

`olivia verify` now checks same-file and cross-file Markdown headings, including duplicate anchors. The [publication hooks](docs/workflows/factory-workflow.md#enable-documentation-checks) reject a renamed heading with stale links even if the working file has been repaired. Rebuild the verifier with [ICU](docs/decisions/verification-stack.md#parser-behavior) and enable the hooks once per clone.

Before the fix, the [rename case](tests/verify.cmake) passed verification and both [Git operations](tests/publication.cmake) succeeded. All eight CTest scenarios now pass in Debug and AddressSanitizer builds. The repository scan and both Clang checks passed.

## Next task

Specify one [factory iteration](docs/workflows/factory-workflow.md#run-one-iteration) with observable acceptance cases for successful publication, failed verification, and changes after independent review. Keep the choice of automation tools open.

