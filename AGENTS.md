# Olivia agent guide

Load context on demand. Start with the user's goal, then use the task table
to find the instructions and evidence you need. Paths in this guide start
at the repository root.

## Find the right guidance

1. Identify the requested outcome, constraints, and any files, symbols, or
   error messages the user named.
2. Select every applicable row in the table. For example, a bug fix that
   changes a tutorial calls for both the bug fix and documentation rows.
3. Open each applicable index before starting that part of the task. Follow
   its instructions to read all the guides in that directory and apply the
   relevant rules.
4. Check the path from the repository root to each file you plan to edit
   for additional `AGENTS.md` instructions. More specific instructions take
   precedence within their directory tree.

## Choose sources by task

| Task | Start with | Consult as needed |
| --- | --- | --- |
| Create, revise, or review a work plan | [Planning index](context/planning/index.md) | Requested outcome, affected files, dependencies, and verification steps |
| Explain behavior | Entry point or named symbol | Callers and examples |
| Fix a bug | Failing case and the code it exercises | Fixtures, logs, and boundary conditions |
| Add or change a feature | Similar behavior and its tests | Public interfaces and affected callers |
| Deliver a change to the Olivia C23 project | [Project documentation](docs/README.md) and [documentation index](context/documentation/index.md) | [Task recording guide](context/documentation/project-tasks.md) and [task log](docs/tasks/README.md) |
| Write, review, or optimize C23 code, headers, or tests | [Coding index](context/coding/index.md) | Module contracts, callers, tests, and build targets |
| Design, run, debug, or review tests | [Testing index](context/testing/index.md) | Behavior contracts, regression cases, fixtures, and test results |
| Design, run, or review a benchmark or verify a performance change | [Benchmark index](context/benchmark/index.md) | Workload, baseline, build settings, and measurements |
| Configure, change, review, or troubleshoot the build | [Build index](context/build/index.md) | CMake files, presets, toolchains, and continuous integration jobs |
| Review a code, test, or build change | [Review index](context/review/index.md) and the applicable technical guides | User requirements, the patch, and affected callers |
| Change development tools | Manifests, scripts, or configuration | Continuous integration jobs and setup instructions |
| Write, edit, or review documentation or specifications | [Documentation index](context/documentation/index.md) | Requirements, examples, and implementation |
| Create a commit or write, edit, or review a commit message | [Commit index](context/commits/index.md) and the relevant diff | Related issues and scope names in recent commits |

## Expand context as needed

- Start with the files the user named. If the target is unclear, search
  filenames and exact terms, then read the matching sections.
- If `context/index.md` exists, consult it for relevant notes. Skip missing
  sources. In a new repository, avoid assuming a technology stack or
  creating placeholder files.
- When the task changes or a dependency leads to another directory, check
  which instructions apply there. Open additional sources only to answer
  a specific question.

## Verify the result

Check claims about current behavior against the available code and tests.
Run the smallest check that demonstrates the requested outcome. Report what
you verified, any discrepancies that affect the task, and any uncertainty
that remains.

For routine local edits, your own focused checks usually suffice. After
implementing and testing a change, follow the [review index](context/review/index.md)
and start one reviewer subagent with a fresh conversation if any of these
conditions apply.

- The user requests an independent review.
- The change affects a public contract, memory safety, concurrency, or a
  persistent data format.
- The change affects shared build rules or how tests are discovered or run.

If you are the reviewer, perform the review yourself.

## Record completed C23 work

Check the [scope rules](context/documentation/project-tasks.md#decide-what-belongs)
before recording a task. Exclude work outside the C23 project, even when
it shares a commit with project changes.

If you authored an eligible change, update the [project documentation](docs/README.md).
Check the [C23 specification](docs/specification.md) and update affected
sections in the same change when behavior, interfaces, or build and test
settings change.
After verification and any required review, record the completed outcome
once in the [task log](docs/tasks/README.md).

## Commit and push reviewed work

After reviewing a plan or implementation and resolving any findings,
always commit the completed work and push it to the current branch's
upstream. This includes planning-only tasks. Follow the
[commit guide](context/commits/index.md), stage only the files in scope
and verify that the remote branch contains the new commits.
