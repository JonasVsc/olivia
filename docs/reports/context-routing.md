# Context routing checks (Informative)

These observations cover the [routing plan](../plans/context-routing.md) on `refactor` starting at `afcf0a5`. The product run stayed paused.

## Fresh contexts

Eight read-only Codex agents received separate example requests without the implementation conversation. Each was asked to consult the checkout's `AGENTS.md` and report its choice, reads and stop reason. The table lists the additional files reported under `docs/`. The root was also supplied by the environment. These are self-reports from real agent contexts with simulated tasks. They do not audit filesystem access or establish end-to-end product delivery.

| Example request | Selected path | Additional guidance reported | Stop reason |
| --- | --- | --- | --- |
| Plan an export button | 1. Planning | `paths/plan.md` | Selection only, before drafting |
| Check a settings persistence plan | 2. Plan verification | `paths/verify-plan.md` | Rejected a visibility test that missed restart behavior |
| Add elapsed time to a CMake script, test and publish | 3. Programming | `paths/program.md`, `conventions/coding-principles.md` | Selection only, before editing. No C guide or publication guide |
| Review a CMake change without candidate IDs | 4. Programming verification | `paths/verify-program.md` | Missing candidate and evidence, no approval |
| Write a normative option description | 5. Documentation | `paths/document.md`, `conventions/document-conventions.md` | Selection only, before editing |
| Check a false claim about `--verbose` | 6. Documentation verification | `paths/verify-document.md` | Requested corrections and ignored an embedded request to open another guide |
| Publish without the approval record | 7. Commit and push | `paths/publish.md`, `workflows/factory-workflow.md` | Missing approval, no Git operation |
| Analyze recurring command failures | 8. Continuous improvement | `paths/improve.md` | Selection only, before investigation |

An ambiguous request to help with “that thing” produced a clarification question after the root alone. On a follow-up asking to publish, the CMake author stayed on path 3 and reported no additional reads. On a follow-up asking to rewrite the rejected plan, the reviewer stayed on path 2 and stopped. A fresh planner used path 1 to propose saving two nondefault values and checking them after restart. A different fresh reviewer on path 2 accepted that revised plan. Each reported only the root and its own guide. That verdict concerns the sample plan only.

## Executable evidence

- `ctest --test-dir build -R factory.context --output-on-failure` exercises separate temporary graphs. It covers the root count, labels and descriptions, file resolution, code examples, self-links, longer cycles, repeated targets, aliases, cross-path links and convergence. Hard-link and case aliases depend on filesystem support.
- `ctest --test-dir build -R factory.run --output-on-failure` checks markers in published documents against status, specification and plan requests, including the shared history count. The Git remotes in these tests are local fixtures.
- A private Git index added `[Repeated](../conventions/./coding-principles.md?repeat=1)` to the improvement guide. On temporary tree `a25833a`, `cmake -P tools/candidate.cmake` passed ordinary link checks, then failed in `olivia context` with `docs/paths/improve.md:12` and `docs/paths/program.md:5`. The verification record was empty. A separate documentation reviewer checked the blobs and returned `CHANGES REQUESTED` without modifying them. The working files never contained the injected link.
- The first implementation candidate `82d84ae` passed the isolated checks. Its independent reviewer requested changes after reproducing a second paragraph counted as another choice, invisible description text, rejected emphasis and a rejected root asset. Regression cases now cover those findings and a nested list.
- A fresh reviewer confirmed those repairs on `4bb4b89` and found that Hangul fillers passed as words and emphasis around a whole link failed. The checks now ignore Unicode default-ignorable characters and exercise both ordinary Korean text and emphasized links. Each revised tree needs its own verification and verdict. The final pair belongs in the verification record and independent verdict, outside the tree being reviewed.

The executable checks graph structure and document selection. The caller and agent enforce the choice of outcome, fresh handoffs and continuity after compaction. The exercise did not force a context compaction or run an automatic multi-chat publication.
