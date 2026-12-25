# Building Olivia (Informative)

Olivia is a software factory in development. We use [Ralph for Olivia](ralph.md) to build it one task at a time. Start each iteration in a fresh chat in this repository. A sufficient opening prompt is “Continue Olivia for one iteration.”

## Working direction

The [Olivia Specification](../specs/README.md) defines the goal of a self-hosting software factory. Begin with manual iterations in this repository. Once we can reliably verify a single iteration, consider automating a bounded loop. The [stack decision](../decisions/verification-stack.md) applies to `olivia verify`. The wider factory architecture remains open.

## Run one iteration

1. Read [the plan](../../PLAN.md). Follow the user's current request first. Otherwise choose the most important unblocked task. Check the relevant specifications, implementation, tests, and working tree before deciding what is missing.
2. For specification work, follow [Document Conventions](../conventions/document-conventions.md). Keep confirmed requirements in [the specifications](../specs/). Record proposals and unresolved decisions in the plan. Ask a focused question if a missing decision blocks the task.
3. Complete just the selected task. A planning iteration compares the specifications with the repository and updates the plan. An implementation iteration includes the focused tests needed to demonstrate the selected behavior. Record unrelated discoveries for later.
4. Check the result against the task's acceptance criteria. For documentation, check links and consistency. For code, run relevant tests and available build checks. For verifier C code, follow the [build, test, and Clang checks](../decisions/verification-stack.md#verification-checks). If a check fails, fix it within the task or leave the task open with the failure recorded.
5. When edits are allowed, refresh the handoff in the plan with the outcome, verification evidence, blockers, and next suggested task. For read-only requests, give the handoff in chat.
6. Automatically commit and push each successful iteration with changes using the steps below. Report the result and stop.

Keep the plan short and replace stale information. If the plan drifts, reconstruct it from the specifications and repository.

## Commit and push

Skip Git writes for read-only requests, incomplete work, failed checks, or iterations with no changes. Respect any explicit limits the user sets on committing or pushing.

1. Review the working tree and index. Stage only the verified task changes and the updated `PLAN.md`. Check the staged diff and run `git diff --cached --check`. Preserve unrelated work, including any changes already staged.
2. Create one commit following [Conventional Commits](../conventions/conventional-commits.md). Describe the task's outcome.
3. Push the commit to the current branch's upstream. For Olivia's `master` branch without an upstream, use `origin/master`. If the destination is unclear or the push would include unrelated commits, keep the commit local and report the blocker. Never force-push.
4. Verify the remote branch contains the commit. Report its short hash and destination. If a Git step fails, stop and report the failure. If the commit exists locally, retry the push with that commit once the issue is resolved.

## Learn from recurring mistakes

When agents repeat a mistake, identify its cause. If the intended behavior is unclear, clarify the specification. If verification missed a defect, add a check that catches it. If agents repeatedly implement the same operation incorrectly or inconsistently, consider making the correct behavior reusable in Olivia’s standard library.

Search for an existing capability first. Reuse it if it already covers the need, or improve it if it falls short. Create a module only when a recurring need has no suitable implementation. Keep one-off logic local.

For a new or changed module, document its behavior under `docs/specs/stdlib/`, implement it in Olivia’s programming language, and add a regression test that reproduces the mistake. For example, if agents repeatedly ignore failing commands, a shared process runner can report nonzero exits consistently.

If the improvement falls outside the current task, record the failure and proposed fix in the plan for a later iteration.
