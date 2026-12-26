# Coding principles

## Design for the task

- Start with the required behavior. Choose the simplest complete implementation that handles success and failure. Leave no placeholders in the selected task.
- Search the code, tests, and standard library specifications first. Reuse an existing operation when it fits. Keep one-off logic local and extract shared behavior when a [recurring need](../workflows/factory-workflow.md#learn-from-recurring-mistakes) justifies it.
- Give each rule one source of truth. Keep related behavior together, expose a small interface, and pass dependencies explicitly.
- Validate inputs at boundaries. Use types that make invalid states difficult to represent. For example, use one file kind instead of independent flags that could mark a path as both a file and a directory.

## Test-driven development

For new behavior and bug fixes, repeat Red–Green–Refactor in small steps within the selected task.

1. **Red.** Write a focused test for the expected observable behavior. For a bug, reproduce it with a regression test. Run the test before changing production code and confirm it fails for the expected reason. Investigate an unexpected pass or an unrelated failure.
2. **Green.** Make the simplest complete change that passes the test. Rerun it alongside the relevant existing tests.
3. **Refactor.** Simplify the code where useful, rerunning tests after each change to keep them green.

For a behavior-preserving refactor, run the relevant tests first and add passing coverage for any gaps before restructuring. For documentation alone, check links and consistency. Finish with the [full verification and independent review](../workflows/factory-workflow.md#run-one-iteration) required for the task.

## Make the reasoning durable

- Encode constraints in types, compiler checks, and shared APIs where practical. Let the formatter and static analyzer enforce repeatable rules.
- Document every test beside its definition. Briefly explain the scenario, the expected observable result, and why it matters. Keep the explanation current when the behavior changes.
- For a regression, identify the original failure and show that the test catches the defect and accepts the fix.
- Record significant decisions and their tradeoffs alongside the affected code or in a decision document. Use short comments for surprising constraints. Flag decisions that need judgment during [independent review](../workflows/factory-workflow.md#independent-review).
- Never weaken a test, warning, or verification step just to pass. If the expected behavior changes, explain why and update the specification and checks together.
