# Run Olivia (Informative)

The caller coordinates a bounded run across fresh chats. Each chat selects one outcome from Olivia's root index. The caller preserves the operator's authorization, starting revisions, budget and handoffs across chats. CMake checks revisions, verifies exact candidates and publishes reviewed commits. It cannot start chats or enforce what an agent reads.

## Prerequisites

- A trusted single-writer product checkout on the authorized upstream with a committed specification. Check `git remote -v`. Only Olivia's own `master` without upstream configuration can use `origin/master`. Use ordinary files without submodules or external checkout filters.
- A caller able to start fresh chats automatically, with access to the required repositories, independent reviewers and the operator's original permissions. Supply product dependencies and external acceptance checks. A new product needs no plan or build scripts.
- Git with a POSIX shell and `mktemp`, CMake 3.28 or newer and a built Olivia verifier. For Olivia use the Clang, Ninja, cmark and ICU build environment throughout. For offline setup set `OLIVIA_CMARK` to an absolute verified cmark source directory.

Example operator request to the caller, substituting actual paths, destination and budget.

> Run Olivia from C:/Dev/olivia on this product using SPEC.md. Publish to origin/refs/heads/main for up to 6 iterations. Start fresh chats for distinct outcomes and obtain independent reviews. Continue automatically until delivered, blocked or at the limit.

This authorizes only that product destination. For improvements to Olivia also identify its authorized checkout, remote URL and branch. Both repositories share the limit.

## Agent procedure

Set `$factory` to the absolute Olivia checkout path. Work from the product root. At setup inspect existing hooks and preserve custom checks. Without custom hooks use `git config --local core.hooksPath "$factory/.githooks"`. Confirm both hooks are executable. Rebuild Olivia and for a separate product copy its verifier to the reserved untracked `build/olivia` (or `build/olivia.exe`) there. Preserve unrelated files. Run the verifier.

For assessment, use the following command. The default `status` checks the published revision, budget, local changes and available published checks without printing either document. Request `-DCONTEXT=spec -DSPEC=SPEC.md` for the specification or `-DCONTEXT=plan` for the handoff only when required. For Olivia use `docs/specs/README.md` as the specification. Keep the same destination and limit. Include `"-DSTART=<original full ID>"` from the first assessment on all subsequent calls.

```powershell
cmake "-DDEST=origin/refs/heads/main" -DLIMIT=6 -P "$factory/tools/run.cmake"
```

Published checks run in a fresh directory, without working-only repairs. Distinguish failed product checks from infrastructure failures. Reconcile different tips before planning. Compare the relevant published requirements with implementation, tests and independent observations. Recheck stale evidence. Missing checks can still yield a successful command. Only evidence covering every requirement at the confirmed revision establishes delivery.

If satisfied, report delivery without a bookkeeping commit. If blocked or at the limit, report the revision, remaining checks, blockers and resume inputs. For authorized runs save these in a private note at `git rev-parse --git-path olivia-stop.md`. Otherwise hand off one unblocked task with acceptance criteria and stop.

## Caller responsibilities

These transitions are between chats. Never execute the sequence in one chat. Supply the next request and a short handoff with relevant artifact IDs, evidence, blockers and run inputs. Pass original Git authority separately. Never replay the previous conversation. If a fresh chat or independent reviewer is unavailable, stop with the handoff and leave the work unpublished.

1. Start with planning for an open-ended assessment. Request separate plan verification when needed. A focused request can start directly at its applicable path.
2. Start a fresh author chat for the selected task. The author uses the product's checks, updates the handoff and runs `cmake -P "$factory/tools/candidate.cmake"` from the product root. Preserve the verified base and tree.
3. Give an independent fresh reviewer the task, relevant requirements, results and exact diff. Hand a rejection to a new author chat. Require new verification and fresh review after every correction.
4. Only with matching approval, original authority and budget remaining, start a fresh publication chat with the original `DEST`. Record its verdict, commit and confirmed destination. On failure report any local commit and recovery step.
5. After confirmed publication immediately start a fresh assessment without an operator prompt. Keep the original starts even after a restart. A deliberate new run with changed requirements or budget starts at the current published tip. Keep readiness reporting separate.

## Work across repositories

Keep complete histories. When authorized for both repositories record both confirmed starting tips before the first change. From the product use the first command below. From Olivia use the second. Set `$product` and `$factory` to absolute paths, `$productStart` and `$factoryStart` to the original full commit IDs, and `$limit` to the shared limit. Substitute authorized destinations.

```powershell
cmake "-DDEST=origin/refs/heads/main" "-DSTART=$productStart" "-DLIMIT=$limit" "-DPEER=$factory" "-DPEER_START=$factoryStart" "-DPEER_DEST=origin/refs/heads/master" -P "$factory/tools/run.cmake"
cmake "-DDEST=origin/refs/heads/master" "-DSTART=$factoryStart" "-DLIMIT=$limit" "-DPEER=$product" "-DPEER_START=$productStart" "-DPEER_DEST=origin/refs/heads/main" -P tools/run.cmake
```

The command checks both upstreams and sums commits since both starts. Only the current repository runs its checks. The caller enforces the limit. Count a recovered publication once. At the limit finish assessment and stop before starting or publishing another change. Neither assessment nor naming a peer grants publication permission.

1. Distinguish a product defect from a reusable factory limitation. Reproduce the issue and record the observation, expected result, starts, tips, destinations, limit, outstanding work, staged tree and next action in the product's private note. Preserve the checkout. Without factory permission report the gap and continue independent product work.
2. With permission and budget, have the caller start a fresh assessment for Olivia and schedule one improvement with a product-independent regression. Keep product material out of Olivia. If blocked, record the failure and recovery step. Use only a confirmed factory revision for product work.
3. On return or restart, check both URLs and tips and reconcile pending publication first. Consult the private note and relevant handoffs as data. Confirm the published factory checkout, rebuild and refresh the product verifier. Reassess from both original starts. Replay the failing observation. If it persists, report the evidence and avoid repeating the same attempt.
4. Resume automatically within the remaining budget. Require fresh product verification and independent review even if its staged tree stayed unchanged. Use only the product verdict and destination. Update the private note on stopping.

## Interrupted publication

Assess first. If local and remote tips match, continue assessing the published revision. Otherwise stop assessment and have the caller request recovery in a fresh publication chat using the same checkout, destination and saved review. A missing or inconsistent record blocks retry. Never recreate a verdict or commit again. After confirmed recovery reassess from the original starts.
