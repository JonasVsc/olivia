# Product development and continuous improvement

These requirements extend [factory readiness](factory-readiness.md). The product and Olivia have separate repositories, specifications, plans, histories and publication permissions. The [iteration rules](iteration.md) apply to each change in either repository.

## Product initialization

An operator **must** be able to start a fresh session with the factory location, a product checkout containing only a committed `SPEC.md`, the authorized destination, the documented prerequisites and a run limit. Olivia **must not** require prior chat history, a prepared backlog, a project template or an implementation.

Olivia **must** inspect the specification and existing files, identify missing prerequisites and choose the most important unblocked outcome. It **must** establish the product's source and resource layout, runnable checks, documentation and `PLAN.md` in the product repository as development proceeds. The plan **must** connect each requirement to an observable check, its current result and remaining work. Olivia **must not** silently change the operator's requirements to fit an implementation.

On restart Olivia **must** reconcile the handoff with the actual repository and results, preserve unrelated edits and continue without duplicating setup. Repeating a satisfied run **must not** create a commit in either repository.

## Product documentation

The product **must** have a `README.md` entry point and its own `docs/` directory. Together they **must** explain prerequisites, setup, build, tests, use, architecture, significant decisions and their tradeoffs. For a game they **must** cover controls, rules and how to produce and launch the playable build.

Olivia **must** update affected documentation in the same reviewed change as the behavior, interface or toolchain it describes. A fresh checkout **must** support the documented commands. A broken link, an unusable command or a documented behavior contradicted by an acceptance check **must** block delivery until repaired.

## Environment independence

Olivia **must** respect the product's selected language, framework, engine, versions and target platform. When the specification leaves a choice open, Olivia **must** record the choice and its rationale. The factory **must** use a common iteration process that can invoke each product's native tools. The verifier's implementation language imposes no language requirement on a product.

The product **must** supply reproducible build and check commands that run against an isolated candidate with the declared dependencies. A missing tool, failed build, missing required asset or skipped required check **must** identify the failure and block publication. Olivia **must not** substitute an available environment for one the specification requires without authorization.

## Continuous improvement across repositories

During each assessment Olivia **must** distinguish product defects from limitations in the factory. Given a reproducible limitation that calls for a reusable improvement, Olivia **must** carry out the following process without requiring the operator to relay findings or restart the product loop.

1. Record the failing observation, expected behavior, current revisions, outstanding product work and how to resume. Preserve the product checkout, including unfinished work. Keep private product details and assets out of the factory.
2. Check authorization for Olivia's repository and destination independently of product authorization. Without it, Olivia **must not** modify or publish Olivia. Report the limitation and continue any independent product work within scope.
3. When authorized, select the highest-priority unblocked factory improvement. Reproduce the limitation with a product-independent regression check, implement the improvement and show that the check now passes. Verify, independently review and publish the factory change in its own iteration. A failed check or missing approval **must** leave the unapproved change out of the product run.
4. Confirm the published factory revision and use it to reassess the original product. Repeat affected verification and obtain fresh independent review before publishing a pending product change. A verdict for one repository **must not** authorize a change in the other.
5. Continue looking for limitations on subsequent iterations. Both types of iteration **must** count against the run's limit. On interruption, exhaustion or a persistent blocker, preserve enough state to resume from the correct repository and revision without repeating publication or looping indefinitely on the same failure.

## Game development readiness

Use an original disposable game and local product remotes. Start from a game specification alone. The specification **must** describe observable gameplay, controls, an objective, success and failure conditions, restart behavior, visible feedback and a delivery target. The agent **must** choose and implement the tasks. The factory **must not** contain the game's rules, assets or a scripted sequence of fixes.

Olivia **must** demonstrate the following cases before reporting game development and continuous improvement ready. Use the [same evidence standard](factory-readiness.md#evidence) and real independent reviews. Keep acceptance observations independent of the implementation.

| Case | Required observation |
| --- | --- |
| Start and deliver | A fresh agent starts from `SPEC.md`, completes successive iterations without operator prompts and produces a playable package. A fresh checkout builds it using the product documentation. The package launches outside the source checkout with only its stated runtime dependencies. |
| Play and inspect | Drive the running game through player inputs. Verify movement, an interaction such as collision, progress, success, failure and restart. Capture actual rendered frames and check the visible changes against the rules. Passing logic tests alone cannot establish visual correctness. |
| Maintain and evolve | Introduce a gameplay regression and a visual regression in disposable checkouts. Show the relevant checks failing and passing after repair. Change a game requirement, update the affected documentation and verify both the change and earlier behavior. |
| Change environments | Exercise the same process on the game and a separate software product using a different toolchain. Demonstrate that an unavailable required tool blocks publication and that restoring it allows verification. Report exactly which environments were demonstrated. |
| Improve while building | During game development, encounter a real factory limitation. Show its failing check, a separately reviewed and published reusable improvement, then the resumed game using that revision to pass the original check. Verify the improvement also works outside that game. |
| Stop and recover | Withhold factory write authorization and confirm Olivia stays unchanged. In an authorized run, interrupt at the transition between repositories and resume in a fresh session. Preserve unrelated work, respect the remaining budget and confirm neither repository receives a duplicate or unreviewed commit. |
| Finish | Verify all requirements on the delivered revisions. Repeat with the same satisfied inputs and confirm both tips remain unchanged. Record both histories, checks, review verdicts, package, gameplay observations, rendered evidence and any open cases. |
