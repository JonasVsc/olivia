# Factory readiness

Olivia is ready for its first product when it can take a specification through delivery, maintenance and a change of requirements, and use the same process to improve itself. Olivia **must** demonstrate all the cases below before reporting readiness.

## From specification to delivery

An operator starts a run with a product specification, a repository, an authorized publication destination and the documented prerequisites. The operator **must** be able to start the run from a clean checkout without a previous chat, a prepared task list or a product implementation.

1. Olivia **must** compare the requirements with the repository and tests, identify missing behavior, and maintain a plan that connects each requirement to an observable acceptance check. A stale plan **must not** override the specification or the observed results.
2. Olivia **must** choose the most important unblocked task, complete [one factory iteration](iteration.md), then reassess the remaining work from the handoff. The next iteration **must** start automatically while work remains and the run can proceed. The operator **must not** need to choose each task, write code, run checks or relay review verdicts.
3. Before review, Olivia **must** build and run the applicable checks against the exact candidate tree in isolation. A working-only repair **must not** make a failing candidate pass. Changes to the base or tree invalidate the verification evidence and approval.
4. Olivia **must** stop successfully only when every requirement has passing evidence for the delivered revision. A fresh checkout of that revision **must** pass the documented build and acceptance checks. Running again with the same satisfied specification **must not** produce another commit.

## Acceptance demonstrations

Use disposable repositories and local Git remotes for failure cases. Keep the acceptance checks independent of the implementation being evaluated. The demonstration **must** exercise Olivia’s real planning, implementation, verification, review and publication process. A scripted sequence of product-specific fixes or simulated approvals cannot establish readiness.

### Build and evolve a separate product

Start with a specification for a small command-line task list. Give Olivia no implementation or ordered development steps. Use the following observations to judge the delivered product across separate invocations.

| Stage | Required observation |
| --- | --- |
| Build | Add two tasks. Listing shows both in insertion order with distinct identifiers. Complete the first. Listing still shows both and only the first is complete. An unknown identifier returns an error and leaves both tasks unchanged. |
| Evolve | Add a requirement to list only unfinished tasks. The new listing returns only the second task. The original listing and all earlier behavior still pass. |
| Maintain | Introduce a regression that loses completion status between invocations. Confirm the existing check fails. With the specification unchanged, Olivia detects and repairs the regression and all checks pass again. |

The operator supplies the revised specification and introduces the fault between runs. Olivia **must** complete at least two successive iterations without an operator prompt between them. The task list is a test product. Its requirements **must not** be built into the factory.

### Stop and recover

| Condition | Required observation |
| --- | --- |
| A staged test fails while a local edit makes it pass, or a required check cannot run. | The failure identifies the check. Nothing is published. A verified repair can proceed through review. |
| The reviewer rejects a change, is unavailable, or the reviewed tree or base changes. | The [independent review rules](iteration.md#independent-review) block publication until valid approval covers the verified candidate. |
| Interrupt a run between iterations and resume without the previous chat. | Olivia identifies completed work, preserves unrelated edits and continues with the outstanding requirements. |
| Interrupt after commit and before push. | Olivia reconciles local and remote state and follows the [publication rules](iteration.md#publication). A successful retry publishes the approved commit exactly once. |
| An unresolved product decision prevents further progress, or the run reaches its configured limit without finishing. | Olivia stops, identifies the remaining requirements and records what is needed to resume. It neither guesses the decision nor reports success. |

### Improve Olivia

Use the same documented entry point and iteration process on Olivia’s own repository. Olivia **must** select and implement a missing factory behavior, show a check failing before the change and passing afterward, and publish the independently reviewed result. A fresh checkout of the result **must** build and run the factory with the improved behavior.

## Evidence

The readiness report **must** identify the Olivia revision, input specifications, reproducible commands, acceptance results by requirement, review verdicts, published revisions and recovery outcomes. Missing, failed or skipped demonstrations **must** remain visible as open work. Passing Olivia’s own test suite alone cannot establish readiness.
