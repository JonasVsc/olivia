# Run Olivia (Informative)

Start a Codex agent in the product checkout. Codex runs the loop, writes code and interprets acceptance results. CMake checks the published revision, verifies candidates and publishes reviewed changes. Use the same entry point with Olivia as the product.

## Prerequisites

- A trusted, single-writer Git checkout with the specification committed on a branch matching its authorized upstream. Check the remote URL with `git remote -v`. Only Olivia's own `master` may use its [fallback](factory-workflow.md#commit-and-push). Use ordinary files, without submodules or external checkout filters.
- A Codex session with access to both repositories, permission to edit and publish to that destination, and fresh independent review agents. Supply any product dependencies and external acceptance checks. A new product needs no plan, code or build scripts.
- Git with a POSIX shell and `mktemp`, CMake 3.28 or newer, and a built [Olivia verifier](../decisions/verification-stack.md#windows-setup). For Olivia itself use that build environment throughout. Optionally set `OLIVIA_CMARK` as in [candidate verification](factory-workflow.md#verify-the-candidate).

Give the agent this request once, substituting the paths, authorized remote and branch, and maximum number of iterations. Use `docs/specs/README.md` and `origin/refs/heads/master` for Olivia.

> Run Olivia using C:/Dev/olivia/docs/workflows/run.md in this repository. Use SPEC.md, publish to origin/refs/heads/main and allow up to 6 iterations. Obtain independent agent reviews. Continue automatically until delivered, blocked or at the limit.

This authorizes only the named product destination. For [factory improvements during development](#work-across-repositories), also identify the authorized Olivia checkout, remote URL and branch. The same limit covers both repositories.

## Agent procedure

Set `$factory` to the absolute Olivia checkout path and work from the product root. Read the repository instructions and [iteration workflow](factory-workflow.md). Inspect hooks before setup. For a checkout without custom hooks run `git config --local core.hooksPath "$factory/.githooks"`. Preserve custom hooks and integrate both checks before continuing. Rebuild Olivia, then for a separate product copy its verifier to the reserved, untracked `build/olivia` (or `build/olivia.exe`) under the product. Preserve unrelated files. Check hook executability and run the verifier.

1. **Assess** with the [run command](../../tools/run.cmake) below. On subsequent calls include `"-DSTART=<original full ID>"` from its first output. Keep the same limit and destination. Read the published specification including its referenced requirements, handoff, implementation and tests. The command runs published checks in a fresh directory without using local repairs. Treat a failing product check as evidence of work. Resolve any infrastructure failure before relying on the result. If the tips differ, reconcile the [publication](factory-workflow.md#commit-and-push) before starting new work.
2. **Decide** by mapping each requirement to a reproducible observation and its current result. Recheck missing or stale evidence, including independent acceptance checks. Distinguish product defects from [reusable factory limitations](#work-across-repositories) on every assessment. If all pass, confirm the revision with the remote and report delivery without making a bookkeeping commit. If the limit was reached or every remaining task needs a decision, stop. Record the revision, remaining checks, blocker and resume inputs in the chat and in a local note at `git rev-parse --git-path olivia-stop.md`. Never infer a product decision from a stale plan.
3. **Implement** the highest priority unblocked outcome with [test-driven development](../conventions/coding-principles.md#test-driven-development). Keep a runnable `tools/check.cmake` in the product that builds and tests it from a fresh checkout, propagating any failures. Create or refresh `PLAN.md` with the requirement map, evidence, blockers and next task. Stage only the task and handoff. If unrelated changes are already staged, use a separate clean checkout of the authorized branch or stop before altering the index.
4. **Verify, review and publish** using the [publication steps](factory-workflow.md#commit-and-push). Invoke `"$factory/tools/candidate.cmake"` and `"$factory/tools/publish.cmake"` from the product root. Include the same `-DDEST` in publication. Supply the independent reviewer with the exact diff, input requirements and verification evidence. Repeat verification and review after changes. Preserve the verdict and pair with the run evidence. On failure report the local commit if any and the recovery step.
5. **Repeat** immediately after each confirmed publication. Report the verdict, commit and destination, end that iteration and return to step 1 without an operator prompt. On a fresh session resume with the same request and original START, reading the repository again. A new run after a deliberate change of requirements or budget starts at the current published tip.

```powershell
cmake "-DSPEC=SPEC.md" "-DDEST=origin/refs/heads/main" -DLIMIT=6 -P "$factory/tools/run.cmake"
```

An assessment can succeed with missing checks. Only the agent's comparison of all requirements with passing evidence at the published revision establishes delivery. Keep the [readiness report](../specs/factory-readiness.md#evidence) separate from individual product handoffs.

## Work across repositories

Keep both checkouts single-writer and use complete histories. When authorized for both, record each confirmed starting tip before the first change. From the product use the first command below. From Olivia use the second. Set `$product` and `$factory` to absolute checkout paths, `$productStart` and `$factoryStart` to the original full commit IDs, and `$limit` to the shared limit. Substitute the actual authorized destinations.

```powershell
cmake "-DSPEC=SPEC.md" "-DDEST=origin/refs/heads/main" "-DSTART=$productStart" "-DLIMIT=$limit" "-DPEER=$factory" "-DPEER_START=$factoryStart" "-DPEER_DEST=origin/refs/heads/master" -P "$factory/tools/run.cmake"
cmake "-DSPEC=docs/specs/README.md" "-DDEST=origin/refs/heads/master" "-DSTART=$factoryStart" "-DLIMIT=$limit" "-DPEER=$product" "-DPEER_START=$productStart" "-DPEER_DEST=origin/refs/heads/main" -P tools/run.cmake
```

The command checks both upstreams and sums commits since both starts. Only the current repository runs its checks. Keep these inputs through restarts. Count a recovered publication once. At the limit, finish assessment and stop before starting or publishing another change. The agent enforces the limit. Neither the assessment nor naming a peer grants publication permission.

1. Reproduce the limitation. In the product's private `olivia-stop.md` record the observation, expected result, both starts and current tips, destinations, limit, outstanding work, staged tree and next action. Preserve the checkout. Without separate factory permission, leave Olivia unchanged, report the gap and continue independent product work.
2. With permission and budget, assess Olivia and select the most important unblocked improvement. Use a product-independent failing check. Keep product material out of Olivia. Complete one [verified and reviewed iteration](factory-workflow.md#run-one-iteration) there. Keep unpublished edits out of product runs. If blocked, record the failure and recovery step before stopping or continuing independent work with the last confirmed factory revision.
3. On return or restart, check both remote URLs and tips and reconcile any [pending publication](#interrupted-publication) first. Read both handoffs and the product's private note. Confirm the published factory checkout, rebuild and refresh the product's verifier. Reassess the product with both original starts. Replay the failing observation. If it persists, report the evidence and avoid repeating the same attempt.
4. Continue the pending task automatically with any remaining budget. Repeat verification and obtain a fresh independent review for the product, even when its staged tree stayed unchanged. Only use the product's own verdict and destination for its publication. Update the local note when stopping so the next session can reconcile it with the two histories.

## Interrupted publication

On restart run the assessment first. If local and remote tips already match, continue assessing that revision. If they differ, inspect the current branch, remote URL, upstream, `git log -1 --format="%H %P %T"` and the record at `git rev-parse --git-path olivia-pending`. Only retry when the remote is the sole parent, the stored review covers that parent and committed tree, and the original destination is still authorized. Use the same checkout and destination.

```powershell
cmake -DRESUME=ON "-DDEST=origin/refs/heads/main" -P "$factory/tools/publish.cmake"
```

This push-only operation uses the saved verdict and verification record, checks the hooks and confirms the tip. Reassess from the original START. If the record is missing or inconsistent, stop and report both tips and the missing evidence. Never recreate the verdict or commit again to resolve a push failure.
