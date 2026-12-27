# Programming (Informative)

Implement one requested change or correction. Inspect the relevant requirements, code, tests and working tree. Preserve unrelated work. Read the following entries only when their condition applies.

- For code or test edits, use the [coding principles](../conventions/coding-principles.md) for design, tests and self-review.
- For C source or headers, apply the [C23 conventions](../conventions/languages/c23.md) for interfaces, ownership and error handling.
- For Olivia's Markdown verifier, use the [verification stack](../decisions/verification-stack.md) for parser behavior, setup and checks. Compare behavior with the relevant requirements in `docs/specs/documentation-verification.md`.

Include supporting tests and documentation in the same candidate. Run focused checks, then the full applicable suite. Review the diff yourself against the acceptance criteria. Report unresolved failures.

For a factory iteration keep a runnable `tools/check.cmake` that builds and tests the product from a fresh checkout. Update `PLAN.md` with the outcome, requirement evidence, blockers and next task. If staging is authorized, check the index for unrelated work first. Use a separate clean authorized checkout or stop if it is occupied. Stage only this change and handoff. Run `git diff --cached --check` and `cmake -P "$factory/tools/candidate.cmake"` from the product root with the built verifier available in `build/`. Use Olivia's absolute checkout for `$factory`.

Hand off the exact verified base and tree, test results and open questions for independent review. A correction invalidates earlier verification and approval. Stop before independent review, commit or push.
