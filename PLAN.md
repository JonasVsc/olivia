# Olivia implementation plan

## Current handoff

The [publication hooks](docs/workflows/factory-workflow.md#enable-documentation-checks) run `olivia verify` on working files and the staged or outgoing tree. Enable them once per clone. The gate currently checks paths only.

Before the hooks, both [publication tests](tests/publication.cmake) reproduced a successful Git operation with a broken link. Review caught a deletion-only push that skipped verification. The push hook now checks working files before reading updates. All seven CTest scenarios pass, including branch deletion, a missing verifier and successful publication after repair. The build, repository path scan and both Clang checks passed.

## Next task

Implement same-file and cross-file Markdown heading checks. Cover the [heading rename and duplicate anchor cases](docs/specs/documentation-verification.md#acceptance-cases) in CTest. Keep file-only links valid after a rename and report a missing file only once per link.

When enabling heading checks, add `# Home` to the `paths` scenario’s `Home.md` fixture so its existing `#home` link stays valid. The missing image should remain the only failure in that scenario.

Once heading checks pass, extend the publication tests to cover a renamed heading and update the workflow’s description of the verifier.

