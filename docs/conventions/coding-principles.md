# Coding principles

## Design for the task

- Start with the required behavior. Choose the simplest complete implementation that handles success and failure. Leave no placeholders in the selected task.
- Search the code, tests, and standard library specifications first. Reuse an existing operation when it fits. Keep one-off logic local and extract shared behavior when a [recurring need](../workflows/factory-workflow.md#learn-from-recurring-mistakes) justifies it.
- Give each rule one source of truth. Keep related behavior together, expose a small interface, and pass dependencies explicitly.
- Validate inputs at boundaries. Use types that make invalid states difficult to represent. For example, use one file kind instead of independent flags that could mark a path as both a file and a directory.

## Make the reasoning durable

- Encode constraints in types, compiler checks, and shared APIs where practical. Let the formatter and static analyzer enforce repeatable rules.
- Test observable behavior. For a regression, explain which failure the test protects against and show that it catches the defect and accepts the fix.
- Record significant decisions and their tradeoffs alongside the affected code or in a decision document. Use short comments for surprising constraints. Flag decisions that need judgment during [independent review](../workflows/factory-workflow.md#independent-review).
- Never weaken a test, warning, or verification step just to pass. If the expected behavior changes, explain why and update the specification and checks together.
