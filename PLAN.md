# Olivia implementation plan

## Current handoff

Olivia’s first use case is [documentation verification](docs/specs/documentation-verification.md). The specification defines the inputs, diagnostics, exit status, and [acceptance cases](docs/specs/documentation-verification.md#acceptance-cases) for `olivia verify`.

Checked the documentation links and reviewed the expected failures against the example files. The command is specified but has no implementation yet.

## Next task

Select and record the implementation language, Markdown parser, and test runner for `olivia verify`. Check what runs in this repository’s Windows environment and how the parser exposes link locations and headings. Record the choice, rationale, and commands needed to build and test the verifier.

## Later iterations

1. Implement the command and test local paths against the two-file example, including missing targets.
2. Add heading checks and cover the remaining acceptance cases.
3. Run the verifier on Olivia itself and add it to the [factory workflow](docs/workflows/factory-workflow.md) before commit and push.

