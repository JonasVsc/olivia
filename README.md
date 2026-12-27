# Olivia

Olivia coordinates isolated Codex sessions for one product at a time per working tree. It preserves plans, test evidence, reviews and decisions as Markdown in the product. Its shared [C23 library](stdlib/index.md) starts empty. The coordinator uses Python 3.11 or later and Git 2.31 or later with no third-party Python packages.

## Set up a product

Give a Codex project access to two independent, non-nested Git repositories. An empty product with an unborn branch works. Run this once from the Olivia checkout, replacing the product path.

```sh
git init -b main ../product
python -m olivia --product ../product setup
```

Setup validates every reading route before saving configuration. It records the Python interpreter and launcher in the product's local Git config, stores per-checkout settings under the Git directory's `olivia/` folder and adds coordination instructions to the product's `AGENTS.md`. It preserves existing instructions and never initializes or clears the library. A new machine or moved checkout needs setup again. Keep both repositories writable for the approved stages. Configure the intended branches, author identity and a single push URL for each required `origin` before delivery.

Start a Codex conversation in the **product**. Ask for the change in ordinary language. For example, “Reject negative order quantities and accept zero.” Review the plan, request changes with feedback, approve a specific version or cancel. The programmer and reviewer work in separate sessions. After product approval the specialist either finds no reusable change or asks for a joint extraction and adoption decision. A proposed scope change needs a revised plan. Approving the final documentation authorizes publication.

## How the host runs agents

The product instructions drive the default Codex host protocol. Every returned request requires a new isolated agent with no inherited history. Only the startup block and the separate input reach that agent. Startup identifies the repositories, role, stage and selected revision. Initial planning receives the literal prompt. Subsequent inputs contain only absolute paths to relevant Markdown records. The coordinator stores the returned report in the task directory on the agent's behalf. The one-use session token belongs to the host.

Use a host with fresh-session support. The host enforces isolation, access permissions and explicit user decisions. The agent performs the actual implementation, runs tests and assesses semantics. The coordinator checks the structural graph, allowed transitions, required reports, test evidence, reviewed file identities, selected library bytes and Git outcomes. A process boundary alone cannot guarantee that an external runner discarded its memory or actually ran a reported test.

For a trusted automated adapter, pass `--runner /path/to/executable` to setup. A Python file is run with the configured interpreter. Each invocation runs a new process in the product, reads one UTF-8 JSON object with `startup` and `input` from stdin and returns one JSON object on stdout. The runner must start a fresh agent for each call. It must not stage, commit or push. Errors hold the pending action. Without an adapter, Codex performs this exchange directly using the product instructions.

## Command reference

Run `python -m olivia --product ../product COMMAND` from Olivia. From the product use the configured interpreter and launcher as described in its guide. Commands return JSON. Requests and named decisions can also be exercised directly for host integration.

| Command | Effect |
| --- | --- |
| `start "request"` | Create a task and start planning. Omit the argument to read stdin. |
| `result ID SESSION` | Read the isolated agent's JSON response from stdin. Advance to the next request or decision. |
| `decide ID approve` | Approve the presented plan or document version. |
| `decide ID changes "feedback"` | Preserve the current version and request revision. Missing feedback leaves the task waiting for `decide ID feedback "text"`. |
| `decide ID cancel` | End an unpublished task locally and retain its records. Restore the prior library installation if the managed files still match the task's copy. |
| `tasks`, `status ID` | Inspect state and outstanding decisions without advancing. |
| `resume ID`, then `confirm ID` | Hold and display an interrupted task. Only confirm after user consent. Recheck the graph and restore the pending action or decision. |
| `validate` | Fully recheck all reading paths for this product. From Olivia without a product, check the live graph. |

Each response includes a Markdown `report` and one `outcome`. See the [role index](AGENTS.md) for the exact stage instructions.

| Stage | Outcomes and additional fields |
| --- | --- |
| `plan` | `ready`. For an existing release, include `adoption` with a full Git `revision` and complete `files` array. |
| `implement`, `library`, `integrate` | `passed` or `failed`, with a nonempty `tests` string. Failure requires stable `issues` IDs. |
| `review`, `library-review`, `integration-review` | `approved` or `rejected`. Rejections require `issues`, plus `target` of `product` or `library` for integration. |
| Any programming or review stage | `scope` with `target` to reopen the affected plan. |
| `assess`, `library-plan` | Initial `none` or `proposal`, revised `ready`. Proposals and revisions include `files`, `replaces`, `dependencies` and `impact`. |
| `document`, `publish` | `ready` with the proposed documents, then `publish` in a separate documentation session after approval. |

## Pauses and recovery

Set either limit independently in the product's optional `.olivia/limits.md`. Defaults are shown. Use one positive integer per line. Values are fixed for the task at creation.

```markdown
Stage limit: 5
Issue limit: 3
```

Use stable issue IDs across attempts. For user feedback, repeat `--issue ID` as needed. Without an ID, identical feedback counts as the same issue. Each failed result counts once, regardless of duplicate findings. Approval ends that stage's streak. Omitted findings are considered resolved.

Failed integration tests go to a fresh integration reviewer for diagnosis. The reviewer identifies the affected repository and rejects the attempt or requests a scope change. A rejection counts once for that round. The corrected product must pass its tests and a new review. A shared correction also needs library tests and approval before reintegration.

At a limit use `decide ID continue` for one extra attempt, `decide ID instruct "text"` to reset only the affected stage, `decide ID replan "reason"` to reset it after revised approval, or `decide ID cancel`. A validation blocker or interrupted invocation consumes no attempt. Inspect the saved state and use the resumption commands after repair. Confirmation never grants a pending approval.

## Reading and integration rules

The [index](AGENTS.md) defines the reading grammar and how to resolve conditions. Structural validation checks all declared edges, including inactive conditions, outside agent context. The local JSON cache compares the configured root, validation rules, current role requirements, revision, path resolutions, file identities and contents. Changes during a check cause a fresh pass or a blocker. Decisions about which conditional guides apply are never cached.

The product pins the source hash and complete dependency table in `.olivia/stdlib.md`. See [integration conventions](guides/integration.md) for supported C23 includes and the managed `vendor/olivia/` directory. A new library revision remains pending through integration review. Products build from their local copies, independent of the Olivia checkout. Other products remain on their approved versions.

Before starting a task, Olivia checks the product's record, dependencies and file contents against the recorded commit. Finish or cancel the task responsible for a pending installation first. If an approved replacement plan withdraws an adoption, Olivia restores the original installation. If manual edits prevent restoration, preserve those edits separately and reconcile the copies with the approved commit. Cancellation leaves other working files in place.

## Publication and history

Every task uses a unique `.olivia/tasks/ID/` directory. Keep independent code edits in separate working trees. Multiple task histories can coexist in one product. Publication includes all nonignored product changes outside other task directories and forces the current task records and managed library files into the commit. Shared changes are limited to `stdlib/`, `guides/` and `tests/`. Check for unrelated changes in those paths before delivery.

Only the approved documentation session requests the publication adapter. It records each destination, base commit and unique delivery marker before committing. It verifies the Olivia push first when required, finalizes the precise reviewed source hash, then commits and verifies the product. Publication checks the current branch of `origin` and requires remote access. Uncertainty pauses the task. A confirmed restart reconciles the journal against local history and the remote branch before repeating any operation.

Keep all shared sources visible to Git. Olivia checks managed files and task records in the index before committing and in the resulting commit before pushing. An ignored library source or a Git filter that changes required bytes blocks delivery.

The product commit contains the pre-push `status.md` snapshot. If a commit fails and the original branch still points at its original tip, the snapshot records the blocker. After the commit, later outcomes live in a local receipt under the product Git directory's `olivia/` folder. Use `status ID` to inspect the receipt. A missing receipt requires confirmed recovery using the saved marker and actual Git history. Never amend a delivery to record its own hash.

## Verification

Run from Olivia with Git and a C23-capable Clang on PATH. The complete check requires CMake 3.24 or later. Set `-DPython3_EXECUTABLE=/path/to/python` if discovery selects a different installation.

```sh
cmake -P tools/check.cmake
```

For focused work run `python -m olivia validate` and `python -m unittest discover -v`. The C23 test uses `CC` or detects a compiler. Tests use disposable repositories and local Git transport, with no external pushes. See [verification scope](PLAN.md) and the [functional specification](SPEC.md).
