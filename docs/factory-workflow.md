# Building Olivia (Informative)

Olivia is a software factory in development. We use [Geoffrey Huntley's Ralph technique](https://ghuntley.com/ralph/) to build it one task at a time. Start each iteration in a fresh chat in this repository. A sufficient opening prompt is “Continue Olivia for one iteration.”

## Working direction

The [Olivia Specification](specs/README.md) defines the goal of a self-hosting software factory. Begin with manual iterations in this repository. Once we can reliably verify a single iteration, consider automating a bounded loop. The implementation language and architecture remain open.

## Run one iteration

1. Read [the plan](../PLAN.md). Follow the user's current request first. Otherwise choose the most important unblocked task. Check the relevant specifications, implementation, tests, and working tree before deciding what is missing.
2. For specification work, follow [Document Conventions](document-conventions.md). Keep confirmed requirements in [the specifications](specs/). Record proposals and unresolved decisions in the plan. Ask a focused question if a missing decision blocks the task.
3. Complete just the selected task. A planning iteration compares the specifications with the repository and updates the plan. An implementation iteration includes the focused tests needed to demonstrate the selected behavior. Record unrelated discoveries for later.
4. Check the result against the task's acceptance criteria. For documentation, check links and consistency. For code, run relevant tests and available build checks. If a check fails, fix it within the task or leave the task open with the failure recorded.
5. When edits are allowed, refresh the handoff in the plan with the outcome, verification evidence, blockers, and next suggested task. Report the result and stop. For read-only requests, give the handoff in chat.

Keep the plan short and replace stale information. If the plan drifts, reconstruct it from the specifications and repository.

## Learn from recurring mistakes

When agents repeat a mistake, identify its cause. If the intended behavior is unclear, clarify the specification. If verification missed a defect, add a check that catches it. If agents repeatedly implement the same operation incorrectly or inconsistently, consider making the correct behavior reusable in Olivia’s standard library.

Search for an existing capability first. Reuse it if it already covers the need, or improve it if it falls short. Create a module only when a recurring need has no suitable implementation. Keep one-off logic local.

For a new or changed module, document its behavior under `docs/specs/stdlib/`, implement it in Olivia’s programming language, and add a regression test that reproduces the mistake. For example, if agents repeatedly ignore failing commands, a shared process runner can report nonzero exits consistently.

If the improvement falls outside the current task, record the failure and proposed fix in the plan for a later iteration.
