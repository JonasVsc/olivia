# Building Olivia (Informative)

Olivia is a software factory in development. We use [Ralph for Olivia](ralph.md) to build it one task at a time. For a single iteration start a fresh chat with “Continue Olivia for one iteration.” For automatic repetition use the [bounded run](run.md).

## Working direction

The [Olivia Specification](../specs/README.md) defines the goal of a self-hosting software factory. Follow the [one-iteration requirements](../specs/iteration.md) in each repository. The [stack decision](../decisions/verification-stack.md) applies to `olivia verify` only.

## Run one iteration

1. Read [the plan](../../PLAN.md). Follow the user's current request first. Otherwise choose the most important unblocked task. Check the relevant specifications, implementation, tests, and working tree before deciding what is missing.
2. For specification work, follow [Document Conventions](../conventions/document-conventions.md). Keep confirmed requirements in [the specifications](../specs/). Record proposals and unresolved decisions in the plan. Ask a focused question if a missing decision blocks the task.
3. Complete just the selected task. For planning, compare the specifications with the repository and update the plan. For new behavior and bug fixes, use [test-driven development](../conventions/coding-principles.md#test-driven-development). Complete Red–Green–Refactor within this iteration. For a behavior-preserving refactor, establish passing coverage first. Record unrelated discoveries for later.
4. Check the result against the task's acceptance criteria. For documentation, check links and consistency. For code, run relevant tests and available build checks. For verifier C code, follow the [build, test, and Clang checks](../decisions/verification-stack.md#verification-checks). If a check fails, fix it within the task or leave the task open with the failure recorded.
5. When edits are allowed, refresh the handoff in the plan with the outcome, verification evidence, blockers, and next suggested task. For read-only requests, give the handoff in chat.
6. For verified changes, follow the [commit and push](#commit-and-push) steps. An independent review agent must approve the changes before either operation. Report the result and stop.

Keep the plan short and replace stale information. If the plan drifts, reconstruct it from the specifications and repository.

## Independent review

Ask a separate agent that did not contribute to the changes to review them in a fresh context. Give it the task, relevant specifications, acceptance criteria, verification results, and exact diff including the handoff. The reviewer works read-only and returns its verdict to the implementing agent.

The reviewer checks scope, correctness, regressions, missing tests, edge cases, unnecessary complexity, and any weakening of verification. For C changes, also check memory safety and resource cleanup. Ask the reviewer to return `APPROVED <base> <tree>` with both full object IDs or `CHANGES REQUESTED` with file locations and actionable findings for any blockers.

The implementing agent resolves findings, reruns the relevant checks, and requests another independent review of the updated diff. Self-review and passing tests cannot substitute for approval. If no independent reviewer is available or approval is missing, stop and report the blocker without committing or pushing.

## Enable documentation checks

Build [the verifier](../decisions/verification-stack.md#windows-setup) in `build/` and enable the tracked Git hooks once per clone. Inspect `git config --get core.hooksPath` and `git rev-parse --git-path hooks` first. Preserve any existing hooks by integrating both checks into them.

For a checkout without custom hooks, run this from the repository root.

```sh
git config --local core.hooksPath .githooks
```

The [pre-commit hook](../../.githooks/pre-commit) checks the index Git selected for the commit. The [pre-push hook](../../.githooks/pre-push) checks each outgoing tip, which can differ from `HEAD`. Both [run the verifier](../../.githooks/verify-tree) on the working files and on a temporary checkout with its own index. A missing executable, checkout failure or verification error stops Git. When renaming a heading, update same-file and cross-file links and stage the repairs together.

Run `ctest --test-dir build -R "^factory[.]" --no-tests=error --output-on-failure` to exercise both hooks against a local bare remote.

## Verify the candidate

Use the [build environment](../decisions/verification-stack.md#windows-setup). For offline runs set `OLIVIA_CMARK` to the absolute path of a verified cmark source directory. Run this from the repository root after staging the handoff.

```powershell
cmake -P tools/candidate.cmake
```

The [candidate command](../../tools/candidate.cmake) checks out the staged tree using a private index. Before any build can generate missing targets, it runs the checkout's existing `build/olivia verify` on that temporary snapshot. Published assessments with a check script use the [same check](../../tools/checkout.cmake). Keep the verifier available in the repository you are assessing, including for a [separate product](run.md#agent-procedure).

The candidate then runs its [check script](../../tools/check.cmake) in the temporary directory. For Olivia this builds the candidate verifier, scans documentation again, runs CTest and checks formatting and static analysis. Keep required dependencies outside the temporary checkout and declare all product checks in the staged script. Use trusted sources and a single writer per checkout. This isolates file versions, without sandboxing the commands.

On success the command prints `Verified <base> <tree>` and records that pair in the worktree's Git directory. Give the reviewer those IDs and check results. A failed run invalidates earlier evidence. If either ID changes, repeat verification and review. Keep the checkout and verification record for any push-only retry.

## Commit and push

Skip Git writes for read-only requests, incomplete work, failed checks, or iterations with no changes. Respect any explicit limits the user sets on committing or pushing.

Rebuild the verifier and confirm [both documentation hooks](#enable-documentation-checks) are active and executable before publishing. Git skips missing or disabled hooks. Never bypass them. On failure, fix the reported problem and repeat verification and review for any changed tree.

1. Review the working tree and index. Stage only the verified task changes and the updated `PLAN.md`. Check the staged diff and run `git diff --cached --check`. Preserve unrelated work, including any changes already staged.
2. [Verify the candidate](#verify-the-candidate) and obtain [independent review](#independent-review) of `git diff <base> <tree>` for the verified pair. Approval applies only to that pair.
3. Automatically run the [publication command](../../tools/publish.cmake) from the repository root with the reviewer's exact approval line and a [Conventional Commit](../conventions/conventional-commits.md) message describing the outcome.
4. Report the short commit hash, destination and review verdict. If a Git step fails, stop and report the failure and whether a local commit exists.

```powershell
cmake "-DREVIEW=APPROVED <base> <tree>" "-DMESSAGE=feat(factory): describe the outcome" -P tools/publish.cmake
```

The command trusts the implementing agent to obtain an independent verdict. It checks the supplied object IDs and cannot authenticate the reviewer. Copy the approval from the reviewer. Never reconstruct it from the current checkout. For a [bounded run](run.md#interrupted-publication), pass `-DDEST=remote/refs/heads/branch` to save the original approval for recovery in the trusted worktree's Git directory.

The command checks the verification record, base and staged tree, commits once, then verifies the sole parent and committed tree. It pushes the checked commit by ID and confirms the remote tip. The Git hooks receive `OLIVIA_REVIEW` for that run and check the actual Git operations. Ordinary Git commands outside the factory retain the documentation checks.

The destination is the current branch's upstream. Use the `origin/master` fallback only when Olivia's `master` has no upstream configuration. An unresolved or ambiguous destination or a remote tip other than the reviewed base leaves the commit local. Never force-push. To retry a failed push after resolving the blocker, use the original approval with `-DPUSH_ONLY=ON` in place of `-DMESSAGE=...`. The command checks the existing commit again.

## Learn from recurring mistakes

When a mistake recurs, identify the failing example and the expected behavior. Clarify the specification if the intent is ambiguous. Then consider two questions independently.

1. **Would shared code prevent the mistake?** Search the codebase and standard library (stdlib) specifications first. Reuse an existing module if it covers the need. Improve it if its interface invites misuse or callers duplicate the same workaround. Create a module only when a recurring operation lacks a suitable implementation. Keep one-off logic local.
2. **What would catch the mistake automatically?** If existing checks let the defect through, strengthen backpressure even when the fix stays local. Choose the fastest reliable check for the failure, such as a compiler diagnostic, static analysis rule, regression test, or sanitizer. Include it in the relevant verification step so a failure blocks commit and push.

Do both when shared code makes correct use easier and a check can detect misuse. For example, if callers repeatedly ignore command failures, a shared C23 process runner could return a `[[nodiscard]]` status. With warnings treated as errors, the compiler rejects a discarded result. A regression test can also confirm that a caller reports a nonzero exit.

For each new or changed module, document its behavior and failure cases under `docs/specs/stdlib/`, implement it in the project language, and add focused regression tests. Demonstrate that the check rejects the failing example and accepts correct behavior. If a separate improvement falls outside the current task, record the example, proposed fix, and check in the plan for a later iteration.
