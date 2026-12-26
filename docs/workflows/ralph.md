# Ralph for Olivia (Informative)

Olivia adapts Geoffrey Huntley’s Ralph technique. Each iteration starts with a fresh chat. The repository carries the work forward.

- **Load only what matters.** Read the plan and the specifications relevant to the task. Inspect the code and tests before assuming anything is missing. A single unsuccessful search can miss an existing implementation.
- **Choose one outcome.** Follow the user’s request or pick the most important unblocked task. If the plan no longer matches the repository, use the iteration to rebuild it from the specifications and current implementation.
- **Get fast feedback.** Run the smallest check that demonstrates the intended behavior. A successful build can hide a placeholder. Use failures to guide corrections and make clear what each test protects.
- **Learn from repetition.** For each [recurring mistake](factory-workflow.md#learn-from-recurring-mistakes), ask whether shared code could prevent it and which automated check would catch it.
- **Leave a handoff.** Record what changed, what passed or failed, and what remains in `PLAN.md`. For a successful iteration with changes, [commit and push](factory-workflow.md#commit-and-push) the work and handoff together, then stop.
