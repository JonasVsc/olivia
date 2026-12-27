# Documentation (Informative)

Identify the reader and requested change. Use only relevant product evidence, including actual behavior, demonstrated commands and confirmed requirements. For Specification work apply the [document conventions](../conventions/document-conventions.md) to distinguish normative requirements from informative material. Keep proposals and unresolved decisions in the plan.

Edit the requested documentation. Check examples, consistency and local links with `build/olivia verify`. For routing changes also run `build/olivia context`. Report any untested claims.

For factory changes update the handoff in `PLAN.md` with the outcome, evidence, blockers and next task. When staging is authorized, preserve unrelated edits and stop if the index contains unrelated changes. Stage the documentation and handoff together. Check `git diff --cached --check` and run `cmake -P "$factory/tools/candidate.cmake"` from the product root using Olivia's absolute checkout for `$factory`.

Hand off the revision or verified base and tree and results. Stop before independent review or publication.
