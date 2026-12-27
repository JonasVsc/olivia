# Olivia

**Functional specification · Version 1.0 · Final**

Olivia is a software factory that runs within a Codex project. A user describes a change in natural language, reviews the plan, and approves the documentation in the same conversation. Olivia coordinates the agents that deliver the change and maintains `stdlib`, a shared library written exclusively in C23 to help agents avoid recurring programming errors.

**Contents**

- [Problem Statement](#problem-statement) · [Goals and Non-Goals](#goals-and-non-goals) · [Normative Language](#normative-language) · [System overview](#system-overview)
- [1. Setup and use](#1-setup-and-use)
- [2. How agents load context](#2-how-agents-load-context) · [Automatic graph validation](#28-automatic-validation-of-markdown-reading-graphs)
- [3. Task workflow](#3-task-workflow) · [Library improvements](#32-continuous-improvement-of-the-stdlib) · [Publication](#33-from-documentation-to-publication) · [Retry limits](#34-retry-limits-and-user-intervention) · [Resumption](#35-resuming-interrupted-tasks)
- [4. Markdown handoffs between isolated sessions](#4-markdown-handoffs-between-isolated-sessions) · [Task status](#required-task-status-file)
- [5. Acceptance criteria](#5-acceptance-criteria) · [Graph validation scenarios](#59-automatic-graph-validation)

## Problem Statement

A user can approve a plan in one conversation and still receive code that misses a requirement. An implementer might overlook an edge case, a reviewer might rely on the implementer's assumptions, or a later agent might need a decision buried in a previous conversation. Each agent needs enough information to do its job independently, including the conventions that apply to the task.

When a fix stays in one repository, agents working on other products can repeat the error. A shared library makes the tested solution available across products while users retain control over which version each product adopts.

## Goals and Non-Goals

### Goals

- Turn a request in Codex into a tested, independently reviewed, documented change with explicit user approvals.
- Give each agent a fresh session, a defined task input, and a predictable way to find the instructions and project files it needs.
- Detect broken reading instructions and cycles before an agent acts on them.
- Identify reusable solutions that prevent concrete programming errors and make them available across projects.
- Keep each product on its approved `stdlib` version until the user approves an update for that product.
- Copy only the C23 source and header files the product needs from its approved library version so it can run without a local Olivia checkout.
- Preserve the complete task record in the product repository and publish one commit with one push per changed repository, regardless of how many correction rounds it took.

### Non-Goals

- Sharing conversation history or session memory as a way to coordinate agents.
- Extracting a library component from every task or moving product-specific rules into the shared library.
- Maintaining implementations of Olivia's `stdlib` in languages other than C23.
- Automatically upgrading existing products whenever Olivia publishes a library change.
- Replacing user approval with a passing test suite or a favorable technical review.

## Normative Language

The key words `MUST`, `MUST NOT`, `REQUIRED`, `SHOULD`, `SHOULD NOT`, `RECOMMENDED`, `MAY`, and `OPTIONAL` in this document are to be interpreted as described in RFC 2119.

`Implementation-defined` means the behavior is part of the implementation contract, but this specification does not prescribe one universal policy. Implementations MUST document the selected behavior.

## System overview

Olivia works across two independent Git repositories. The product repository contains the software the user is building. The Olivia repository contains the instructions agents follow and the shared C23 library. Throughout this specification, `stdlib` refers to Olivia's own library. A product can start with an empty repository and use solutions that Olivia has accumulated through work on other products. Agents use the configured Olivia directory during development. Olivia copies the required `.c` and `.h` files into the product repository. The delivered product builds and runs without the Olivia directory.

Olivia automatically checks the full set of Markdown reading paths and blocks execution if any path is invalid. Before each invocation, it verifies that the result still applies.

Olivia starts each agent in a fresh session and supplies the Olivia directory path configured during project setup. The agent reads `AGENTS.md` in that directory first and follows the Markdown instructions for its role. Each stage writes its Markdown results to the task's own directory under `.olivia/tasks/` in the product repository. Olivia passes the next agent only the paths to the files it needs. A reviewer can consult the approved plan and inspect the implementation without inheriting the programmer's conversation.

| Stage | Who decides | What happens next |
| --- | --- | --- |
| Product plan | User | Approve the plan, request changes with feedback, or cancel the task. Only approval starts implementation. |
| Implementation and tests | Independent reviewer | Rejection sends the work back for correction and retesting. Approval starts the assessment of potential library improvements. |
| Library improvement assessment | `stdlib` specialist | A useful improvement leads to an extraction plan. Otherwise, the product proceeds directly to documentation. |
| Library improvement, when applicable | User and independent reviewers | One user decision approves extraction and adoption for the originating product. Independent reviews cover the library and then the integrated product. |
| Documentation and publication | User, then documentation agent | The user approves the documents. If the library changed, the documentation agent publishes Olivia first and confirms its push before committing the product. |

Sections 1–4 define the operating rules. Section 5 gives observable acceptance criteria. Examples and sample record layouts illustrate these rules without adding requirements.

## 1. Setup and use

### 1.1 Two Git repositories in the Codex project

To set up a new product, the user creates a Codex project with access to two directories. Each directory corresponds to an independent Git repository. The directory names below are illustrative.

| Directory | Initial contents | Purpose during a task |
| --- | --- | --- |
| `product/` | An initialized, empty Git repository. | Holds the implementation, tests, product documentation, and task records under `.olivia/tasks/`. |
| `olivia/` | Olivia's repository, including the agent guides and shared `stdlib`. | Supplies instructions and solutions that agents can reuse across products. |

The user configures the path to the Olivia directory once during project setup. Olivia MUST retain that path for the project and supply it to every agent as a startup instruction. The user MUST NOT be required to repeat the path in prompts or configure it separately for each role.

Before setup can finish, Olivia MUST validate every role's Markdown reading graph as specified in Section 2.8. This check works with an empty product repository.

Olivia's `stdlib` MUST be implemented exclusively in C23. It MUST be empty when Olivia is first created. Setting up another product with the same Olivia repository MUST preserve the library's existing contents.

After setup, the user can make an ordinary request in Codex, such as “Implement order imports.” Olivia MUST select the appropriate agents and present the plan for approval without requiring the user to choose an agent or repeat the workflow instructions for each request.

### 1.2 Per-project stdlib versions

Each project MUST retain its current `stdlib` version until the user approves an update for that project. For the product that prompted a library change, approval of the extraction plan authorizes the adoption described in that plan under Section 3.2. This approval MUST NOT change any other product's version. Each other product requires its own user approval before adopting the update.

The version identifier MUST be the Git commit hash in the Olivia repository from which the product's `stdlib` files originate. For example, if two products use the same Olivia commit and the user approves a later commit for product A, only A changes its recorded hash. Product B retains its previous hash even if its tests pass with the newer code.

#### Product library record

Each product that incorporates the `stdlib` MUST maintain `.olivia/stdlib.md` at the root of its repository. This Markdown file describes the product's current integration across tasks. Olivia MUST update it whenever the integration changes and include the updated file in the same product commit as the corresponding changes.

| Required field | Contents |
| --- | --- |
| Olivia source commit | The Git commit hash identifying the approved library revision in the Olivia repository. |
| Incorporated files | The complete list of `.c` and `.h` files copied into the product, including required dependencies. |
| Source and destination paths | For each file, its path relative to the Olivia repository root and its path relative to the product repository root. |
| File dependencies | The dependency relationships among the incorporated files, including files needed indirectly. |
| Last integration task | The identifier of the most recent task that changed the product's library integration. |

The record MUST describe the full current selection, even when a task changes only part of it. Adding a function from the same approved revision can change the file list, dependencies, and last integration task without changing the source commit. An unrelated product change leaves the record intact.

The product record is separate from Olivia's discovery index in Section 2.6 and the per-task records in Section 4.1. Its repository-relative paths describe file provenance and do not require the local Olivia checkout to build or run the product.

### 1.3 Responsibilities

| Role | Responsibility | Output |
| --- | --- | --- |
| Olivia | Validate reading graphs, coordinate agents, maintain task status, monitor retries, and request user decisions. | The task advances, pauses for input, resumes with confirmation, or ends when the user cancels. |
| Planner | Consult the `stdlib` index and identify relevant solutions while drafting the product plan. | A product plan for user approval. |
| Programmer | Check the `stdlib` index independently, implement approved changes, integrate library functions, correct defects, and run tests. | Changes, test results, and a request for review. |
| Reviewer | Check the `stdlib` index independently, identify defects and duplication, and trace integration failures to the product or library. | Technical approval or findings that identify where corrections are needed. |
| `stdlib` specialist | Inspect approved code for reusable solutions that prevent agent errors. | An extraction plan for user approval or a direct handoff to documentation. |
| Documentation agent | Update the affected documents, incorporate feedback, and publish the approved delivery. | Approved documentation and confirmation of each required push. |

The reviewer decides whether the work passes technical review. The user approves plans and documentation. Approval of a library plan includes adoption by the originating product within the approved scope. When the programmer requests a review, Olivia MUST start a separate session for the reviewer.

## 2. How agents load context

Olivia MUST verify that the reading graph is valid before starting any agent (Section 2.8). Every invocation MUST start in a fresh session, including a return for corrections. Olivia MUST NOT transfer messages, conversation summaries, or memory from previous sessions or other projects. Reusable knowledge lives in Olivia's guides and library.

1. At every invocation, including retries, corrections, and resumptions, Olivia MUST provide the configured directory path as a startup instruction separate from the current stage's task input.
2. The agent MUST first read `AGENTS.md` at the root of that directory. This file briefly explains how to work with Olivia and indexes the instructions by role and task.
3. The agent selects its role guide and reads the stage input, opening the supplied task files as needed to evaluate the reading conditions.
4. The agent follows every mandatory and applicable conditional reference. It consults the project files it needs and investigates unclear conditions under Sections 2.4 and 2.5.
5. The agent writes its stage results to Markdown files in the task directory as specified in Section 4.1.

### 2.1 Locating AGENTS.md and selecting a guide

The index MUST be accessible from the first prompt, even when the product repository is empty. For example, if the configured Olivia directory is `/work/tools/olivia`, every agent starts by reading `/work/tools/olivia/AGENTS.md`. The directory name and location can vary by project.

The following example index uses paths relative to the configured Olivia directory.

| Task | First guide | Topics |
| --- | --- | --- |
| Plan a product change | `guides/planning.md` | Plan template, `stdlib` index, and acceptance criteria. |
| Implement or correct code | `guides/programming.md` | Coding conventions, style, best practices, `stdlib` index, library use, and test commands. |
| Review work | `guides/review.md` | Review criteria, `stdlib` index, duplication checks, and report format. |
| Assess library improvements | `guides/stdlib.md` | Extraction criteria, existing solutions, and C23 integration conventions. |
| Document and publish | `guides/documentation.md` | Documentation standards and publication procedure. |

The user's original prompt MUST be the initial planner's only task input. For a user-requested revision, the planner receives the three file paths specified in Section 3.1. For the first implementation, the programmer MUST receive only the path to the approved product plan as task input. The programmer finds coding conventions through the index without access to the planning conversation.

### 2.2 Acyclic reading graphs

For every agent role, the Markdown references reachable from `AGENTS.md` MUST form a directed acyclic graph (DAG). Each Markdown file is a node. Each reference in the reading instructions is a directed edge from the referring file to the referenced file. This rule applies to all current and future roles. Section 2.8 defines how Olivia enforces it.

A sequence of one or more references MUST NOT lead back to its starting file. This prohibits self-references, indirect cycles, and paths back to `AGENTS.md`. The rule covers every branch, even one the current task never follows.

#### Valid documentation graph

```mermaid
flowchart TD
    I["AGENTS.md"] --> A["documentation.md"]
    A --> B["api-guide.md"]
    A --> C["ui-guide.md"]
    B --> D["style.md"]
    C --> D
```

Both guides can reference `style.md`. The shared file has no path back to either guide or to any of their ancestors.

#### Prohibited cycle

```mermaid
flowchart TD
    I["AGENTS.md"] --> A["A.md"]
    A --> B["B.md"]
    B --> C["C.md"]
    C -->|Prohibited reference| A
```

The path is valid until `C.md` refers back to `A.md`. Skipping a second read of `A.md` would stop an infinite traversal, but the graph remains invalid until a reference in the cycle is corrected.

The acyclicity rule governs file references. The workflow can still return rejected work to the programmer. Each new invocation begins in a fresh session and reads `AGENTS.md` again.

### 2.3 Mandatory and conditional reading

Each Markdown file in a reading graph MUST specify which referenced files are mandatory and the conditions for reading every other referenced file. This rule starts at `AGENTS.md` and applies at every level. A file with no outgoing references ends that branch.

- **Mandatory reading.** Whenever an agent reaches a file containing a mandatory reference, it MUST read the referenced document.
- **Conditional reading.** If a condition holds, the agent MUST read the referenced document. If the condition is false, the agent MUST NOT follow that particular reference.
- **Multiple applicable branches.** The agent MUST follow all applicable branches. A shared document remains mandatory if any active path requires it.

The complete graph includes conditional references even when their conditions are false for the current task. A conditional reference cannot make a cycle valid.

#### Example contents of `guides/programming.md`

The following format is illustrative. The reading rules apply to every role.

```markdown
## Mandatory reading

- Read [Style](style.md).
- Read [Testing](testing.md).
- Read the [stdlib index](../stdlib/index.md).

## Conditional reading

- If the task changes the user interface, read [Frontend](frontend.md).
- If the task changes the server, read [Backend](backend.md).
- If the task changes the schema or queries, read [Database](database.md).
```

Suppose `frontend.md` also requires `accessibility.md`. The table shows which files the programmer reads after `AGENTS.md` and `guides/programming.md`.

| Scope of change | Always required by the programming guide | Additional files for this task |
| --- | --- | --- |
| Adjust only a form's layout | `style.md`, `testing.md`, `stdlib/index.md` | `frontend.md`, `accessibility.md` |
| Change only a server-side discount calculation | `style.md`, `testing.md`, `stdlib/index.md` | `backend.md` |
| Add a field to the UI, API, and database schema | `style.md`, `testing.md`, `stdlib/index.md` | `frontend.md`, `accessibility.md`, `backend.md`, `database.md` |

The accessibility guide is mandatory within the frontend branch. A server-only change leaves that branch inactive.

### 2.4 Resolving uncertain reading conditions

If the stage input and the instructions already loaded do not establish whether a condition applies, the agent MUST first inspect the project files it considers relevant. It MUST then reassess the condition and take the action specified below. This rule applies to every agent at every level of the graph.

| Finding | Required action |
| --- | --- |
| The condition applies. | Read the guide and follow its instructions. |
| The condition does not apply. | Skip this reference. Read the same guide if another active branch requires it. |
| The available files leave the condition unresolved. | Read the guide as a precaution and follow its instructions without asking the user to decide whether to read it. |

For example, the plan calls for a filter on the order list. If the code and tests establish that filtering uses only data already on screen, the agent can skip the reference to `database.md`. If the task requires a query change or the investigation is inconclusive, the agent reads the guide.

Reading a guide as a precaution does not authorize a database change or an expansion of the approved scope.

### 2.5 Reading project files by relevance

Every agent MAY consult any project file it considers necessary to complete its task, subject to the environment's access permissions. Neither the plan nor the guides need to enumerate every product file an agent might read.

| Context source | How the agent uses it |
| --- | --- |
| Stage handoff | Read the Markdown files identified by the paths supplied for this stage. Other agents' conversations remain isolated. |
| Olivia's instructions | Use the directory path supplied at startup to read `AGENTS.md` first, then follow the mandatory and conditional rules in the acyclic graph. |
| Project files | Select relevant files during investigation or execution, including dependencies absent from the plan. |

For example, the approved plan calls for a filter on the orders screen. While inspecting the UI component, the programmer discovers a service the plan never mentions. The programmer can inspect the service and its tests without access to the planning conversation. The programmer can also edit the service if the change is necessary to deliver the approved filter and stays within the approved scope (Section 3.1).

### 2.6 Independent stdlib discovery

The planner, programmer, and reviewer MUST each consult the `stdlib` Markdown index independently in every invocation, including corrections and repeat reviews. Each of these three role guides MUST list the index as mandatory reading. Each agent starts with `AGENTS.md` and follows its own guide to the index. An earlier agent's findings MUST NOT substitute for this check.

| Role | When to consult the index | What to check |
| --- | --- | --- |
| Planner | Before presenting the plan for approval. | Identify existing functions relevant to the requested behavior and describe applicable reuse opportunities in the plan. |
| Programmer | Before implementing or correcting the change. | Verify whether an existing function meets the approved requirements, even if the plan names no candidate. |
| Reviewer | Before issuing the technical decision. | Compare the implementation with available functions and flag unnecessary duplication in the review findings. |

For a product with an approved `stdlib` version, agents MUST check the index for that version under Section 1.2. For an existing integration, the source commit in `.olivia/stdlib.md` identifies that version. A function available only in a newer version requires approval of that update before use.

If a new product has no approved revision yet, agents use the index in the configured Olivia directory for discovery. Consulting that index does not authorize copying any files. The user MUST approve the revision before the product adopts it. An empty library has an index with no available functions. Agents MUST still consult it and can then proceed without a match.

The example path `stdlib/index.md` is relative to the configured Olivia directory. The index and its references follow the acyclic and conditional reading rules in Sections 2.2–2.4. For example, an entry could direct agents working on numeric validation to a guide for nonnegative values. A task unrelated to numeric validation can skip that guide while still consulting the index.

### 2.7 Selective integration of C23 source and header files

The programmer MUST implement every new or modified `stdlib` function in C23. The reviewer MUST verify that the library implementation uses C23 exclusively before approving it.

When a product adopts a `stdlib` function, Olivia MUST copy into the product repository only the `.c` source files and `.h` header files required to use that function. The selection MUST include all direct and transitive library dependencies required by the product. All selected files MUST come from the same version approved for that product under Section 1.2.

Olivia MUST exclude unrelated library files. During integration, the programmer MUST prepare the product library record with the selected files, paths, dependencies, and task ID. For an existing revision, the programmer also records the approved source hash. For a new revision, that field remains pending until publication under Section 3.3.

The reviewer MUST verify the version, completeness, and relevance of the selected files and check their paths and dependencies against the record. When this task creates the library revision, the reviewer checks the actual files against the approved library changes. The selection applies to files, so a required source file can contain more than one function.

Olivia MUST document the C23 file selection and integration conventions in Markdown. Agents MUST follow these conventions when integrating or reviewing a library function. References to the integration guides follow the reading rules in Sections 2.2–2.4.

For example, suppose the product uses a function declared in `quantity.h` and defined in `quantity.c`. Its implementation calls a helper declared in `bounds.h` and defined in `bounds.c`. If these are the only dependencies, Olivia copies those four files and leaves unrelated files such as `dates.c` and `dates.h` in the library.

The delivered product MUST work without a local checkout of the Olivia repository. Installing dependencies, building and testing the product, and running it MUST NOT require a path into that checkout. The directory configured in Section 2.1 is for agent startup.

### 2.8 Automatic validation of Markdown reading graphs

Olivia MUST use a deterministic validator to check the complete reading graph rooted at the configured `AGENTS.md`. Validation runs outside agent sessions. It MUST cover every role and every mandatory and conditional reading reference, including branches that no current task activates. Olivia MUST NOT rely on an agent to detect invalid references as it reads. The Markdown syntax for declaring reading references is `Implementation-defined`. The validator and agent guides MUST use the same conventions.

#### When validation runs

| Event | Required check |
| --- | --- |
| Project setup | Validate the complete graph before marking setup complete. |
| Start of each task | Check the current graph before planning. Run a full validation unless a cached success is still valid. |
| Before every agent invocation | Verify that the current graph has passed validation. This includes revisions, corrections, repeat reviews, retries, and resumptions. |
| Change to a guide, index, or reading reference | On detecting the change, immediately invalidate the affected result and revalidate the complete graph before work continues. This applies to changes during a task as well as changes between tasks. |

A single successful check can cover overlapping events when the graph is unchanged. For example, a full check at task start can cover the first invocation if Olivia confirms the inputs are still current.

#### What the validator checks

1. **Identify reading instructions.** Follow references declared under Sections 2.1–2.3, including the `stdlib` index selected under Section 2.6 and its reading instructions. Ordinary links in documentation and task records do not create reading edges. Inspecting a project file under Section 2.5 does not add it to the graph.
2. **Resolve targets.** Resolve each relative path from the file containing the reference. Paths that resolve to the same file MUST identify the same node. Retain the original reference and its source line for diagnostics. The root and every target MUST exist and be readable.
3. **Check all branches.** Include conditional edges without evaluating their conditions. Each reading reference MUST be identifiable as mandatory or conditional, with a condition for the latter. An instruction that the validator cannot resolve MUST block execution.
4. **Detect cycles.** Reject a self-reference or any path back to an ancestor, including `AGENTS.md`. Two branches MAY converge on a shared file if no path leads back to an ancestor. Reaching a file already checked on a completed branch is insufficient evidence of a cycle.

Only the structure is validated here. Each agent still reads `AGENTS.md` first, evaluates its own conditions, and consults the required guides and indexes in its own session. Validation MUST NOT load all reachable files into the agent's context.

#### Cache validity

Olivia MUST support caching successful structural checks. It MAY reuse a result only when it can establish that all inputs to that check are unchanged. These inputs include the configured root, reachable file contents, resolved targets and their availability, the applicable `stdlib` index revision, and the rules used to interpret references.

A changed, added, renamed, replaced, or deleted file that affects the graph MUST invalidate the prior result. If the cache is absent, stale, incomplete, or unverifiable, Olivia MUST run a full validation. If the inputs change during a check, Olivia MUST discard that result and validate the current graph before proceeding. A previous success MUST NOT override a subsequent failure.

The cache stores structural results only. It MUST NOT supply task-specific reading choices, agent context, or evidence that another agent has already read a guide. Cache storage and the method for establishing that inputs are unchanged are `Implementation-defined`.

#### Blocking behavior and diagnostics

If validation fails or cannot establish validity, Olivia MUST leave setup incomplete or pause the affected task. While blocked, Olivia MUST NOT start an agent, advance a stage, commit, or push. It MUST tell the user which check failed and identify the files involved.

- For a cycle, report the complete ordered sequence back to the starting file, with the source file and line of every edge.
- For a missing or unreadable target, report the referring file, source line, written reference, and resolved target. If the root itself is unavailable, report the configured root path.
- For an invalid reading instruction, report its file, line, and the reason it could not be interpreted.

For example, the cycle in Section 2.2 could produce the following report. Each row shows one reference in traversal order. The last reference is conditional and resolves to the same `A.md` as the first row's source.

| Source file | Line | Written reference | Resolved target |
| --- | --- | --- | --- |
| `guides/A.md` | 8 | `B.md` | `guides/B.md` |
| `guides/B.md` | 12 | `C.md` | `guides/C.md` |
| `guides/C.md` | 5 | `../guides/A.md` | `guides/A.md` |

For an existing task, Olivia MUST record the blocker in `status.md` and preserve the pending action, artifacts, approvals, and attempt history. A validation failure MUST NOT count as a rejection or an attempt, reset a counter, or consume an authorized extra attempt.

After correction, a full validation MUST pass. Setup can then finish. For an interrupted task, Olivia MUST also show the saved state and obtain confirmation under Section 3.5 before resuming at the pending step. A successful check alone grants no approval and performs no publication operation.

## 3. Task workflow

Every transition that invokes an agent requires a valid reading graph under Section 2.8. The retry limits in Section 3.4 apply to every automatic retry in Sections 3.1–3.3, including the loops in the diagrams. When a limit is reached, Olivia MUST pause before starting the next attempt. All required approvals remain in effect.

### 3.1 From prompt to delivery

```mermaid
flowchart TD
    A["Request in Codex"] --> B["Draft product plan"]
    B --> C{"User decision"}
    C -->|Approve| E["Implement and test"]
    C -->|Request changes| D["Collect required feedback"]
    D -->|Feedback provided| R["Revise plan in a fresh session"]
    R --> C
    C -->|Cancel| X["End task without publication"]
    E -->|Scope change needed| B
    E -->|Ready for review| F{"Reviewer approves product?"}
    F -->|No| E
    F -->|Yes| G{"Useful library improvement?"}
    G -->|No| J["Update documentation"]
    G -->|Yes| H["Run the stdlib workflow"]
    H -->|Integration approved| J
    J --> K{"User approves documentation?"}
    K -->|No| J
    K -->|Yes| L{"Did the stdlib change?"}
    L -->|No| M["Publish to the product repository"]
    L -->|Yes| N["Publish Olivia, then the product"]
```

#### Product plan decisions

The planner turns the original prompt into a product plan. Olivia MUST present the current version to the user and offer three distinct actions. Implementation MUST wait for explicit approval.

| User action | Required behavior |
| --- | --- |
| Approve | Pass only the path to the approved version to the programmer as task input. |
| Request changes | Require feedback describing what to change. If it is missing, ask for it and wait. Do not start a revision or implementation while feedback is missing. |
| Cancel | End the task without starting implementation. Do not commit or push to either repository. |

Once the user supplies feedback, Olivia MUST start a fresh planning session. Its task input MUST consist of exactly three Markdown file paths in the current task directory.

1. The original user prompt.
2. The most recent product plan presented to the user.
3. The user's feedback on that version.

The planner MUST incorporate the feedback, save a new plan version without overwriting earlier drafts, and present it for a new decision. The cycle MUST continue until the user approves a version or cancels the task. A request for changes MUST NOT cancel the task. Cancellation does not require revision feedback.

#### Implementation and review

The programmer MUST implement the approved change, write and run tests, and request independent review. The product MUST pass its tests before technical approval. If the product reviewer rejects the change, the programmer MUST correct it, rerun the tests, and request another review. The cycle continues until technical approval, subject to the pause rules in Section 3.4.

The three independent checks in Section 2.6 look for existing functions. When the product adopts an existing function, the programmer and reviewer follow the selective copying rules in Section 2.7. After the reviewer approves the product change, Olivia MUST invoke the `stdlib` specialist to identify possible additions or improvements under Section 3.2. The specialist MUST wait for that approval.

#### Programmer write access and scope changes

The programmer MAY create, modify, or delete files in the product repository as needed to implement or correct the approved change. This permission covers code and tests, including files the plan does not list. An unlisted file alone does not require a new approval.

If the work would change the approved scope, Olivia MUST return the task to planning. The planner MUST prepare a revised plan, and the programmer MUST NOT implement the scope change until the user explicitly approves that plan. This rule also applies to corrections requested during review.

For example, the approved plan calls for filtering orders by status. The programmer can update the order service and add a test even if the plan lists only the UI component. Adding a new order status would change the scope and require approval of a revised plan.

Changes to the shared `stdlib` remain subject to Section 3.2. The programmer MUST NOT create commits or push changes in either repository. Only the documentation agent publishes the approved work under Section 3.3.

### 3.2 Continuous improvement of the stdlib

Olivia maintains the `stdlib` to prevent programming errors through reusable code. The specialist examines the approved implementation for opportunities to add a new solution or improve an existing one.

**If there is no useful improvement**, Olivia MUST leave the library and approved product implementation unchanged and proceed directly to documentation. It MUST NOT prepare an extraction plan, ask for permission to skip extraction, replace code, or request an integration review for that task.

**If there is a useful improvement**, the specialist MUST present an extraction or improvement plan. If the user rejects it, the user MUST specify what to change. If suggestions are missing, Olivia MUST request them. The specialist MUST revise and resubmit the plan in light of the feedback. Library implementation MUST wait for user approval.

#### Joint approval of extraction and adoption

The originating product is the product whose task prompted the proposed library change. Before requesting approval, the specialist MUST identify that product and describe how it will adopt the resulting `stdlib` revision. The extraction or improvement plan MUST include all four items below.

| Required item | What the plan must specify |
| --- | --- |
| Files to incorporate | The `.c` and `.h` files to copy into the originating product. |
| Implementations to replace | The existing product code that the library functions will replace and where the product will call them. |
| Dependencies | The direct and transitive dependencies needed for the selected files. |
| Expected product impact | The effects on product behavior and integration, including what must remain unchanged. |

**One user approval authorizes both the library change and its adoption by the originating product.** For work within that scope, Olivia MUST proceed to integration after the library passes its tests and independent review, without asking the user to approve adoption again. The approval applies only to the change described in the plan. It does not authorize future library updates or adoption by other products.

The plan describes the proposed change before the Olivia commit exists. The documentation agent records the resulting source commit hash at publication under Section 3.3. Recording that hash does not require a second adoption decision.

#### Library review and product integration

The following flow applies within the approved scope. If a correction changes the scope of either plan, Olivia MUST return the affected work to planning and obtain user approval of the revised plan before implementing that correction.

```mermaid
flowchart TD
    A["Plan extraction and product integration"] --> B{"User approves both?"}
    B -->|No| C["Collect user suggestions"]
    C --> A
    B -->|Yes| D["Implement or correct the C23 library"]
    D --> T["Run library tests"]
    T --> E{"Tests pass and reviewer approves?"}
    E -->|No| D
    E -->|Yes| F["Programmer integrates approved files"]
    F --> P["Run product tests"]
    P --> G{"Tests pass and reviewer approves integration?"}
    G -->|Yes| I["Proceed to documentation"]
    G -->|No| H{"Reviewer identifies defect location"}
    H -->|Product| J["Programmer corrects product integration"]
    J --> P
    H -->|Library| D
```

1. **Library implementation and review.** The programmer MUST implement the approved library change in C23 and run the library tests. An independent reviewer MUST check the change against the library plan. Integration MUST wait for passing tests and technical approval of the exact library revision covered by the user-approved plan.
2. **Integration.** Olivia MUST start a fresh programmer session for each integration or reintegration. The programmer MUST copy only the required `.c` and `.h` files under Section 2.7, replace the original product implementation with a call to the library function or update the existing integration, run the product tests, and request independent review.
3. **Integration review.** A reviewer in a fresh session MUST compare the integrated product with the approved product plan, examine the test results, and verify that the product works without a local Olivia checkout. If integration fails, the reviewer MUST identify whether the defect lies in the product or the library and record that finding in the task's Markdown review report.

#### Correcting a failed integration

| Defect location | Required correction | Checks before advancing |
| --- | --- | --- |
| Product integration | A programmer in a fresh session MUST correct the product code or its use of the approved library files. | Rerun the product tests and submit the corrected integration for a new independent review. |
| Shared `stdlib` | A programmer in a fresh session MUST correct the library in the Olivia repository. | Rerun the library tests and obtain a new independent library review. After all integration prerequisites are met, reintegrate the corrected files, rerun the product tests, and request a fresh integration review. |

**Every library correction MUST pass the library tests and a new independent review before reintegration.** Technical approval of an earlier revision does not cover a later correction. A correction within the approved scope retains the user's original adoption authorization. Patching only the product's local copy of a defective library function does not satisfy this requirement.

Olivia MUST keep documentation and publication blocked until the product tests pass and the integration reviewer approves the integrated product. Approval of the library alone cannot release the task to documentation.

#### Guidance for identifying reuse opportunities

The following questions illustrate how the specialist can assess a change against the current library.

1. What specific mistake might another agent make when implementing this behavior?
2. Which part of the solution could another product use without importing business rules specific to the original product?
3. Which test would show that the solution prevents the mistake and preserves the expected behavior?

| Situation | Example decision |
| --- | --- |
| A validation check incorrectly treats zero as negative. The mistake could recur across products. | Propose a validation function with tests for negative, zero, and positive values. |
| The change updates one store's welcome message. | Keep the change local and proceed to documentation. |
| The product already uses a library function that handles all required cases. | Keep the existing function and proceed to documentation. |

### 3.3 From documentation to publication

1. The documentation agent MUST update the documents affected by the change and present them to the user.
2. If the user rejects the documents, Olivia MUST start a fresh documentation session to incorporate the requested changes and resubmit the result. The cycle continues until user approval, subject to the pause rules in Section 3.4.
3. Agents MUST NOT commit or push before the user approves the documentation. After approval, only the documentation agent is authorized to commit and push. It MUST create **exactly one commit per changed repository and confirm one successful push of that commit**. Planning, programming, review, and documentation revisions MUST NOT produce intermediate commits.
4. Olivia MUST mark the task complete only after the documentation agent confirms all required pushes.

| Task outcome | Product repository | Olivia repository |
| --- | --- | --- |
| The product changes without modifying library code. This includes adopting an existing version approved by the user. | 1 commit and 1 push | No commit or push |
| The product changes and the task adds or improves a library function. | 1 commit and 1 push | 1 commit and 1 push |

The documentation agent MUST include the product changes, a record of the stages performed, and **every file in the current task's `.olivia/tasks/<task-id>/` directory** in the single final product commit. The agent MUST NOT include pending changes from another task's directory.

When the library changes, the Olivia commit MUST include the library changes, corresponding tests, and documentation. All task records, including those from library work, belong in the product commit. The agent MUST record the commit ID and push outcome for each affected repository so that the task can resume after an interruption.

#### Publication order

If the `stdlib` changed, the documentation agent MUST create the Olivia commit, push it, and confirm that the intended remote branch contains that commit **before creating the product commit**. If the library did not change, the agent MUST skip publication to the Olivia repository.

When the product's library integration changes, the documentation agent MUST finalize `.olivia/stdlib.md` before creating the product commit.

- **New Olivia revision.** Use the hash of the Olivia commit created and confirmed for this task. Verify that the recorded source paths at that commit match the library files reviewed for integration.
- **Existing Olivia revision.** Use the hash of the approved source commit, even when a newer commit is available.

The agent then creates the single product commit, pushes it, and verifies it on the intended remote branch. Finalizing the record MUST NOT introduce an extra commit.

```mermaid
flowchart TD
    A["Documentation approved"] --> B{"Library changed?"}
    B -->|Yes| C["Commit and push Olivia"]
    C --> D{"Olivia push confirmed?"}
    D -->|Yes| J["Record confirmed Olivia hash"]
    J --> E["Commit and push product"]
    B -->|No| K{"Integration changed?"}
    K -->|Yes| L["Record approved source hash"]
    L --> E
    K -->|No| E
    D -->|No| F["Pause and notify user"]
    E --> G{"Product push confirmed?"}
    G -->|No| F
    G -->|Yes| H["Complete task"]
```

#### Recovering from publication failures

If a commit or push fails, or a push cannot be confirmed, Olivia MUST pause publication immediately and tell the user which operations succeeded, which failed or remain uncertain, and what is pending. Section 3.5 governs confirmation before resumption.

After the user confirms resumption, the documentation agent MUST compare the task's recorded commit IDs and push outcomes with the actual local and remote Git state. It MUST perform only the pending operations in the order above. A failed or unconfirmed push MUST NOT cause the agent to create a second commit for the same change.

| Verified state for a required repository | Action on resumption |
| --- | --- |
| The task's commit was never created. | Create it once when its prerequisites are satisfied, then push and verify it. |
| The task's commit exists locally and the intended remote branch does not contain it. | Push the existing commit and confirm the result. |
| The intended remote branch already contains the task's commit, even if the original acknowledgment was lost. | Record the push as confirmed and skip both commit and push for that repository. |
| The agent cannot determine whether a required operation succeeded. | Keep publication paused and report the uncertainty. Do not repeat an operation whose outcome is unknown. |

If publication stops after the Olivia push and before the product commit, the agent MUST use the confirmed Olivia commit ID from this task when finalizing `.olivia/stdlib.md`, even if the remote branch has advanced.

For example, if Olivia is already published and the product push fails, the agent reuses the existing product commit. If verification shows both pushes succeeded, the agent can complete the task without issuing another Git write.

### 3.4 Retry limits and user intervention

Olivia MUST support two independently configurable limits in Markdown. It MUST use the default for each limit that has no configured override. After each outcome, Olivia MUST check both limits and pause the task as soon as **either** limit is reached.

| Limit | Default | Counting rule |
| --- | --- | --- |
| Consecutive rejections per stage | 5 | Count one rejection per rejected result in the same task and stage, regardless of how many findings it contains. Approval ends the streak for that stage. |
| Unsuccessful attempts to resolve the same issue | 3 | Count each completed attempt that leaves the same issue unresolved. A single attempt counts at most once for that issue. Resolution ends that issue's streak. |

A failed attempt can count toward both limits. Rejections from different stages MUST NOT be combined into one stage count. Separate issues MUST NOT be combined into one issue count. Starting a fresh agent session MUST NOT reset the task's counters.

For example, if five successive submissions to product review are rejected for different reasons, Olivia pauses on the fifth rejection. If three attempts to fix the same validation defect fail, Olivia pauses immediately after the third failed attempt even when the stage has fewer than five rejections.

#### What happens at a limit

Olivia MUST preserve the task files and execution state, including the current stage, outstanding issues, counters, and pending action. It MUST present a report identifying the limit or limits reached, the attempts made, their outcomes, and the remaining difficulties. If both limits are reached at once, Olivia reports both in a single pause.

While paused, Olivia MUST wait for an explicit user decision. It MUST NOT start another attempt, advance to the next stage, commit, or push.

#### Counter behavior after user intervention

At a retry limit, Olivia MUST apply the user's decision to the affected stage. The configured limits remain unchanged.

| User action | Effect on counters and execution |
| --- | --- |
| Continue | Keep the current counts and authorize exactly one additional attempt within the approved scope. If the stage still fails, pause again before any further retry. If it passes, proceed through the normal workflow. |
| Provide new instructions | Reset the affected stage's active rejection and unresolved-issue counters to zero and apply the instructions in a new round. Any scope change still requires replanning and approval. |
| Replan | Return the affected work to planning. Keep the active counts while the revised plan is pending or rejected. Reset the affected stage's counters only after the user approves the revised plan. |
| Cancel | End the task without further attempts, commits, or pushes. Preserve its records locally. |

A single **Continue** decision grants one additional attempt even if both limits triggered the pause. For example, after five consecutive rejections, the user can authorize a sixth attempt. If that attempt is rejected, Olivia MUST report the outcome and wait for another decision before starting a seventh.

Olivia MUST preserve the complete attempt history for every action, including cancellation. A reset affects only the active counters of the relevant stage. Earlier attempts, their outcomes, and the user's decisions remain in the task's Markdown records. Counters belonging to other stages MUST remain unchanged.

Continuing or providing instructions does not count as technical approval. Tests, independent reviews, and user approvals required by the current stage still apply. In particular, a paused library correction cannot be reintegrated until the corrected revision passes its tests and a new library review.

### 3.5 Resuming interrupted tasks

When Olivia detects an interrupted task, it MUST show the user the recorded task state and ask for explicit confirmation before resuming. The summary MUST identify the task, the last completed stage, the pending step, and any outstanding decision or blocker. Olivia uses the task's `status.md` file described in Section 4.1.

1. **Before confirmation.** Olivia MUST leave the task on hold. It MUST NOT resume implementation, start a retry, advance the workflow, commit, or push. Declining or deferring resumption leaves the task available for later recovery.
2. **After confirmation.** Olivia MUST resume at the pending step once the graph check in Section 2.8 passes. If the check fails, the task stays blocked and the pending action remains unchanged. An interrupted stage remains incomplete. When the step requires an agent, the agent MUST start in a fresh session, read `AGENTS.md` first, and follow the applicable guide. Olivia supplies the original prompt for an initial planning invocation (Section 2.1) or only the required handoff paths for later stages (Section 4.1).
3. **Pending decisions.** Confirmation restores the workflow at its recorded decision point. It MUST NOT substitute for a pending plan approval, technical review, library adoption decision, or documentation approval. If the task was waiting for a retry decision, Olivia MUST restore that pause and present the choices in Section 3.4. If the user already authorized one additional attempt, resumption preserves that authorization without granting a second attempt.

For example, if a session ends after a library correction passes its tests but before independent review, Olivia shows that review is pending. After confirmation, it starts a fresh review session. Reintegration still requires approval of the corrected library.

## 4. Markdown handoffs between isolated sessions

### 4.1 Task directories and handoffs

Olivia MUST create a dedicated directory for each task under `.olivia/tasks/` at the root of the product repository. The path for a task is `.olivia/tasks/<task-id>/`. The directory name MUST distinguish the task from all other tasks in that product. The placeholder `<task-id>` does not prescribe a naming scheme. Olivia MUST create any missing parent directories so the first task can start in an empty product repository.

Each stage, including a repeated stage after rejection, MUST write its results to one or more Markdown files in the same task directory. This includes records from the `stdlib` stages. The shared Olivia repository contains the agent guides and library code. It MUST NOT serve as the product's task directory.

When handing work to the next agent, Olivia MUST provide only the paths to the Markdown files needed for that stage. Olivia MUST NOT include the file contents, a conversation transcript, a summary of another session, or a list of unrelated task files in the handoff. The configured Olivia directory remains a separate startup instruction under Section 2. It tells the agent where to read `AGENTS.md` first.

The programmer and product reviewer MUST each receive the path to the version of the product plan approved for the work being implemented or reviewed. If an earlier draft and an approved revision coexist, the path MUST identify the approved revision. The reviewer can then compare the changes against the user's decision independently.

Each agent retains the right to inspect relevant product files under Section 2.5. Code, tests, and product documentation remain in their respective repositories.

#### Required task status file

Olivia MUST maintain `.olivia/tasks/<task-id>/status.md` in each task directory. It MUST create the file when the task starts and keep it current as the workflow advances, pauses, receives a decision, or records an attempt. The file MUST contain the following information.

| Field | What Olivia records |
| --- | --- |
| Task ID | The identifier of the task whose directory contains the file. |
| Current state | The current stage and whether work is in progress, waiting for input, paused, or otherwise blocked. |
| Last completed stage | The last stage known to have finished, or an indication that none has finished yet. |
| Next pending step | The next unfinished action, including any required approval, review, or retry decision, and whether a single additional attempt is already authorized. |
| Attempt counters | Active counts for consecutive rejections by stage and unsuccessful attempts by unresolved issue, updated according to Section 3.4. Earlier attempts remain in the task history. |
| Approvals received | The decisions already granted and the plan, change, or document version each covers. |
| Artifact paths | Paths to the Markdown records needed to resume the pending step. |

Olivia uses this record to reconstruct the pending handoff. The record does not replace the approved plan or grant an agent the conversation history of an earlier session. An unexpected interruption MUST NOT reset counters or turn an unfinished action into a completed one.

The product commit includes `status.md` as it exists when that commit is created. Olivia MUST preserve the publication results needed for recovery under Section 3.3. When determining whether publication is complete, Olivia MUST reconcile that snapshot with later recorded outcomes and the verified Git state. A pre-push snapshot alone cannot justify repeating a publication operation. Recording the product commit ID and subsequent push confirmation MUST NOT require amending that commit or creating an additional one.

#### Complete task history in Git

Olivia MUST preserve all task files through publication, including drafts, rejected plans, intermediate reviews, correction records, test results, and final documents. A later revision MUST preserve earlier versions so that the single product commit can capture every round. The filename examples in Section 4.2 illustrate one way to preserve revisions.

For a delivered task, the complete history is versioned at publication under Section 3.3. If the user cancels during planning or at a retry limit, Olivia MUST preserve the existing task records locally without committing or pushing them. During execution, each handoff still contains only the file paths needed by the receiving agent. Keeping the full history requires no intermediate commits.

### 4.2 Example handoffs for a plan revision and a code correction

Suppose the user requests changes to the first plan for task `001`, provides feedback, and approves the second draft. The task directory is `.olivia/tasks/001/`. All paths below are relative to the product repository root. The task ID, filenames, and version suffixes are illustrative.

| Receiving session | Paths supplied as task input | Purpose |
| --- | --- | --- |
| Planner revising the first draft | `.olivia/tasks/001/prompt.md`, `.olivia/tasks/001/plan-v1.md`, `.olivia/tasks/001/feedback-v1.md` | Produce `plan-v2.md` for a new user decision. |
| Initial programmer | `.olivia/tasks/001/plan-v2.md` | Implement the approved plan. |
| Product reviewer | `.olivia/tasks/001/plan-v2.md`, `.olivia/tasks/001/implementation-1.md` | Compare the implementation and test results with the approved plan. |
| Programmer after rejection | `.olivia/tasks/001/plan-v2.md`, `.olivia/tasks/001/review-1.md` | Correct the reported defects within the approved scope. |
| Product reviewer after correction | `.olivia/tasks/001/plan-v2.md`, `.olivia/tasks/001/implementation-2.md` | Review the corrected implementation against the same approved plan. |

In this example, the final product commit includes the prompt, feedback, both plan versions, and all implementation and review records. Only the planner revising the first draft receives its path. The programming and review sessions use `plan-v2.md` as their plan reference. Each session reads `AGENTS.md` before opening its task files. The same handoff rules apply to the library and documentation stages.

### 4.3 Illustrative task records

The examples below show how to organize stage results. The required plan details in Section 3.2 and status fields in Section 4.1 apply regardless of layout.

| Record | Example contents | Used by |
| --- | --- | --- |
| Product plan | Objective, scope, expected behavior, constraints, verifiable acceptance criteria, and test strategy. | Product programmer and reviewer. |
| Implementation result | References to changes, commands run, results, and outstanding failures. | Reviewer for the relevant stage. |
| Technical review | Version reviewed and decision. For a rejection, the failed criterion, location, and steps to reproduce the problem. | Olivia to determine the next stage and the programmer to correct the problem. |
| Library plan, when applicable | Required integration details from Section 3.2, plus the error to prevent, any existing solution, the proposed interface, and library tests. | Programmers implementing or integrating the library and their reviewers. |
| User decision | Stage, version presented, selected action, and feedback when requesting changes. | Olivia to control progression and the agent preparing the next revision. |
| Delivery record | Summary of stages, decisions, tests, and changes to the product, library, and documentation. | Documentation agent preparing the corresponding commit. |

**Corrections.** A correction session can use the paths to the approved plan and the failed review as shown in Section 4.2. The programmer inspects relevant code and tests under Section 2.5. Section 3.1 governs any change to the approved scope.

**Approval scope.** For example, an in-scope library fix retains the user's adoption authorization but requires new library tests and review. Changing the behavior promised in the plan requires a revised plan and user approval.

### 4.4 End-to-end example

A user wants an order importer to reject negative quantities and accept zero. The approved plan covers `-1`, `0`, and `1`. The first implementation rejects quantities when `quantity <= 0`. The reviewer rejects the change because the zero case fails. In a fresh session, a programmer uses the plan and findings to correct the condition to `quantity < 0` and retest all three cases.

After product review, the specialist proposes a reusable C23 function for validating nonnegative values. The plan lists `quantity.c`, `quantity.h`, and their dependencies, identifies the check to replace in the importer, and specifies that the accepted quantities and error message must stay the same. The user approves extraction and adoption together. The programmer implements and tests the function, and a reviewer checks it. After technical approval, a programmer in a fresh session copies the required files into the product repository, replaces the local check with a call to the function, and runs the product tests. The programmer records the files, paths, dependencies, and task ID in `.olivia/stdlib.md`, leaving the new commit hash pending. A fresh reviewer checks that record and verifies all three cases in the actual importer, including the error message shown to the user.

The documentation agent updates the import guide and documents the function. After user approval, the agent commits and pushes the library change to Olivia. After confirming that push, the agent fills in the Olivia commit hash in `.olivia/stdlib.md`. It then commits and pushes the product changes together with that record. Another product can later adopt the function without access to the order system or the original conversation.

## 5. Acceptance criteria

Unless otherwise stated, the scenarios use the default retry limits and begin with no prior failures.

### 5.1 Workflow and user approvals

| ID | Scenario | Observable result |
| --- | --- | --- |
| CA-01 | Olivia invokes an agent for the first time or for a correction. | The agent starts a fresh session with no prior conversation history, reads `AGENTS.md` first, and follows the reading path for the task. |
| CA-02 | The initial plan awaits the user's decision. | No agent begins implementation. |
| CA-03 | The user approves the initial plan. | The programmer receives only the path to the approved plan as task input, without the planning conversation or inline plan text. |
| CA-04 | The reviewer rejects two consecutive attempts to implement the product change. | Each rejection triggers another round of corrections, tests, and review. The specialist assesses possible library improvements only after the reviewer approves the product change. |
| CA-05 | The user rejects the extraction proposal without specifying changes. | Olivia asks the user for suggestions and keeps library implementation on hold. |
| CA-06 | The user requests changes to the `stdlib` proposal. | The specialist presents a revised proposal. Implementation waits for the user's approval. |
| CA-07 | The product tests pass, but the library reviewer rejects the extraction. | The programmer corrects the library and resubmits it for review before replacing the local code. |
| CA-08 | Replacing the local code with the approved library changes the product's behavior. | The integration reviewer rejects the change. Documentation and publication remain blocked. |
| CA-09 | The user rejects the documentation twice. | In each round, the documentation agent incorporates the requested changes and resubmits the documents. No agent commits or pushes to either repository before approval. |
| CA-10 | The user approves the documentation after several rounds. The `stdlib` is unchanged. | The documentation agent creates one commit containing the product changes and a record of the stages, then pushes it once to the product repository. The Olivia repository remains untouched. |

### 5.2 Project setup and shared library versions

| ID | Scenario | Observable result |
| --- | --- | --- |
| CA-11 | The user submits the first request with an empty product repository and access to Olivia. | Olivia locates the index, starts planning, and presents the plan without requiring any existing product files. |
| CA-12 | Olivia starts with an empty `stdlib`. | Planning, implementation, testing, and product review can proceed without any existing library functions. |
| CA-13 | The specialist finds no useful improvement, whether the `stdlib` is empty or already in use. | The library and the approved product implementation remain unchanged. Olivia invokes the documentation agent next without asking the user for another decision. |
| CA-14 | A second product uses the same Olivia repository after the first product contributes a function. | The function is available for reuse without access to the first product's conversation history. The second product keeps its current library version until the user approves an update. |
| CA-15 | A task adds or improves a `stdlib` function. Both the product and library go through several corrections, and the user approves the documentation. | The documentation agent creates exactly one commit and performs one push per repository. The task completes only after both pushes are confirmed. |
| CA-16 | The product starts using an existing function without changing the `stdlib`. | The documentation agent publishes only to the product repository. There is no commit or push to the Olivia repository. |
| CA-17 | After a new `stdlib` release, the user approves the update for product A but rejects or defers it for product B. | A adopts the approved version. B retains its previous version, even on a new task or when its tests pass with the new version. |
| CA-18 | For product B, the user approves a `stdlib` version that Olivia has already published. | B adopts the approved version. A retains its version. Nothing new is published to the Olivia repository. |

### 5.3 Reading graphs and context isolation

| ID | Scenario | Observable result |
| --- | --- | --- |
| CA-19 | A reading path starts at `AGENTS.md`, continues through `A.md` and `B.md`, and ends at `C.md`. | The path is valid. Adding a reference from `C.md` to `A.md` makes the path invalid for every agent. |
| CA-20 | A file refers to itself or leads back to `AGENTS.md` through other files. | The reading path is invalid even if the agent can skip the second read. |
| CA-21 | Two branches reference the same conventions file, and no reference leads back to an ancestor. | The reading path is valid. Sharing a file across branches creates no cycle. |
| CA-22 | A rejection triggers a new programming session. | The programmer reads `AGENTS.md` again. Repeating a workflow stage across sessions leaves the reading path valid. |
| CA-23 | A task changes only the form layout in the example in Section 2.3. | The programmer reads `AGENTS.md`, the programming guide, the `stdlib` index, and the style, testing, frontend, and accessibility guides. The programmer skips the backend and database guides. |
| CA-24 | The task meets more than one condition in the same file. | The agent follows all applicable branches and evaluates the instructions in each document it reaches. |
| CA-25 | An active branch requires a guide that another branch references under a false condition. | The agent reads the guide required by the active branch. The false condition disables only its own reference. |
| CA-26 | A conditional reference creates a cycle, but the condition is false for the current task. | The reading path remains invalid. The check for cycles covers every reference in the graph. |
| CA-27 | An agent is unsure whether a condition applies. The relevant project files confirm that it does. | The agent examines those files before loading the guide, then follows the guide's instructions. |
| CA-28 | The agent determines that the condition is false, and no other branch requires the guide. | The agent continues without loading the guide. |
| CA-29 | Examining the relevant files leaves the condition unresolved. | The agent reads the guide as a precaution without pausing to ask the user whether to read it. |
| CA-30 | The programmer identifies a necessary dependency that neither the plan nor the reading path mentions. | The programmer can inspect the dependency's code and tests without asking the user to add those files to the plan. |
| CA-31 | A new agent needs to examine files another agent has already consulted. | The new session starts without the previous agent's conversation history. The agent reads `AGENTS.md`, follows its reading path, and can consult the same files if relevant. |

### 5.4 Write access, startup, and task records

| ID | Scenario | Observable result |
| --- | --- | --- |
| CA-32 | Implementing the approved change requires creating, modifying, or deleting a product file that the plan does not list. | The programmer can make the necessary change without a second approval as long as the work remains within the approved scope. |
| CA-33 | During implementation or review, a proposed change goes beyond the approved scope. | Olivia returns the task to planning. The programmer does not implement the scope change while the revised plan is pending or rejected. Work on that change can start only after explicit user approval. |
| CA-34 | The product and library pass review, and the user approves the documentation. | The programmer makes no commits or pushes in either repository. Only the documentation agent commits and pushes the approved work to each changed repository. |
| CA-35 | During setup, the user configures the Olivia directory at a custom location. The product repository is empty. | The first agent reads `AGENTS.md` from that location without requiring the path in the prompt or a copy of the index in the product repository. |
| CA-36 | A task passes through planning, implementation, review, and a correction. The user later starts another task in the same project. | Every invocation receives the configured directory path separately from its task input. Each session reads the index first without inheriting conversation history or requiring another setup. |
| CA-37 | Two tasks are active in the same project. Both have a planning and a review stage. | Each task has a distinct directory. Each stage writes its Markdown results only to its own task's directory. |
| CA-38 | A rejected draft and an approved revision both exist in the task directory. | The programmer and reviewer receive the path to the same approved revision. The handoff excludes the rejected draft, unrelated files, inline contents, and earlier conversations. |
| CA-39 | A failed review triggers a correction followed by another review. | Each invocation records its result in Markdown. Each new agent receives only the paths needed for its stage, separate from the Olivia startup path, and reads `AGENTS.md` first. |
| CA-40 | Products A and B share an Olivia installation. Each starts its own task `001` in an empty product repository. | Olivia creates `.olivia/tasks/001/` under each product root. Each task writes its Markdown records only to its own product, including records of any library work. The shared Olivia repository receives no task files. |
| CA-41 | A task produces two plan drafts, several reviews, corrections, and final documentation. The user approves the documentation. | The single product commit contains every file in that task's directory, including the rejected draft and all intermediate rounds. No intermediate commits were created. |
| CA-42 | Task A changes the library while task B has unpublished records in the same product. | The product commit for A includes all of A's task files, including its library review records, and excludes B's pending records. The Olivia commit contains the library changes, tests, and documentation without the product's task files. |

### 5.5 Library discovery and C23 integration

| ID | Scenario | Observable result |
| --- | --- | --- |
| CA-43 | The plan identifies a suitable library function. The programmer uses it and requests review. | The planner, programmer, and reviewer each consult the Markdown index in their own session, even when the preceding stage already identified the function. |
| CA-44 | The planner overlooks a function in the approved version and the product implementation duplicates it unnecessarily. | The programmer performs an independent lookup. If duplication remains, the reviewer checks the index and reports it. Correction and repeat review sessions each consult the index again. |
| CA-45 | The first task starts with an empty library. | All three roles consult the empty index and proceed without a match. The specialist still evaluates potential improvements after product approval. |
| CA-46 | A matching function exists only in a newer library version. | The agents use the approved version's index. The product cannot adopt the newer function without user approval of the update. |
| CA-47 | A task adds or changes a `stdlib` function and integrates it into the product. | The reviewer verifies that the implementation uses C23 exclusively and that the product follows the Markdown conventions for integrating the approved version. An implementation in another language fails review. |
| CA-48 | A product using the `stdlib` is checked out in a clean environment with its normal prerequisites and no local Olivia repository. | The documented dependency installation, build where applicable, tests, and execution succeed without the agents' configured Olivia path. |
| CA-49 | The product works on the programmer's machine only because it uses a header or library file from the local Olivia checkout. | The reviewer rejects the dependency on the local Olivia checkout even if tests pass on that machine. |
| CA-50 | The selected function requires `quantity.c` and `quantity.h` and depends on a helper in `bounds.c` and `bounds.h`. No other library files are needed. | The product receives exactly those four files from the approved version. It builds, passes its tests, and runs without the local Olivia repository. |
| CA-51 | The copied files include a helper from an unapproved version or a library file the product does not need. | The reviewer rejects the integration even if the product happens to build and its tests pass. |

### 5.6 Plan revisions and integration failures

| ID | Scenario | Observable result |
| --- | --- | --- |
| CA-52 | The user requests changes to a product plan without explaining what to change. | Olivia asks for feedback and keeps the task open. Neither a new planner nor a programmer starts while feedback is missing. |
| CA-53 | The user provides feedback on the latest product plan. | A fresh planner receives only the paths to the original prompt, that plan, and the corresponding feedback as task input. It preserves the previous plan and presents a revised version. |
| CA-54 | The user requests changes to versions 1 and 2 and approves version 3. | The second revision uses the original prompt, version 2, and feedback on version 2. All drafts remain available. The first programmer receives only the path to version 3. |
| CA-55 | The user cancels the task during initial planning, including after a revision. | The task ends without implementation. The records remain local, and neither repository receives a commit or push for the canceled task. |
| CA-56 | The user approves the extraction plan, and the library then passes its tests and review. | A fresh programmer session integrates the approved files, runs the product tests, and requests review from a separate session. |
| CA-57 | The product passes the wrong argument to a correct library function. | The reviewer identifies a product defect. The programmer fixes the call, reruns product tests, and requests a new integration review. The library remains unchanged. |
| CA-58 | Integration exposes a defect in the shared library. The corrected library passes its tests but has not passed a new review. | Reintegration remains blocked. If the reviewer rejects the correction, the next correction requires another test run and another review. |
| CA-59 | An in-scope library correction passes tests and a new review under the approved extraction plan. | The programmer reintegrates the corrected files and reruns product tests. Documentation and publication remain blocked until the integrated product passes its own review. |
| CA-60 | An integration fix would change the scope of the product or library plan. | Olivia returns the affected work to planning. Implementation of the scope change waits for the user's approval of the revised plan. |

### 5.7 Retry limits, interruption, and user intervention

| ID | Scenario | Observable result |
| --- | --- | --- |
| CA-61 | A reviewer rejects five consecutive submissions in the same stage for different issues. | Olivia pauses after rejection five and before the next attempt. Earlier rejections in other stages do not contribute to the count. |
| CA-62 | Three attempts in fresh sessions fail to fix the same issue. The stage has fewer than five rejections. | Olivia pauses immediately after the third failed attempt. The report identifies the issue and describes all three attempts. |
| CA-63 | The Markdown configuration sets the stage limit to two and leaves the issue limit unspecified. | Two consecutive rejections in that stage trigger a pause. The issue limit remains three. |
| CA-64 | One attempt reaches both configured limits. | Olivia pauses once, identifies both triggers, and preserves the task files, pending action, and counters. No automatic retry or publication occurs. |
| CA-65 | A task is paused during library correction. | The user can continue, provide instructions, replan, or cancel. No action bypasses library tests, fresh review, or required approval before reintegration. |
| CA-66 | A new task starts and later completes a stage. | Olivia creates `status.md` in the task directory and updates the seven fields in Section 4.1 to reflect the completed stage and next action. |
| CA-67 | Olivia detects an interrupted implementation. The user defers resumption. | Olivia presents the saved state and asks for confirmation. No work resumes and the task remains available. |
| CA-68 | The user confirms resumption of an interrupted correction. | A fresh agent reads `AGENTS.md` first and works from the pending step using the required artifact paths. The interruption preserves attempt counts and existing approvals. |
| CA-69 | The user confirms resumption while independent review or user approval is pending. | Olivia returns to that decision point. Confirmation alone cannot satisfy a pending review or approval. |
| CA-70 | A session ends while the task is paused at a retry limit. | After the user confirms resumption, Olivia restores the pause and presents the intervention options. It does not automatically start another attempt. |
| CA-71 | Both limits trigger together. The user selects Continue once. | Olivia preserves the counters and authorizes one additional attempt in total. If the stage still fails, Olivia reports the result and pauses again. |
| CA-72 | The user provides new instructions within the approved scope at a retry limit. | The affected stage starts a new round with both active counters reset. The configured limits, other stages' counts, and prior attempt history remain intact. |
| CA-73 | The user selects Replan, requests a revision, and then approves the revised plan. | Counts for the affected stage remain unchanged until the approval, then reset. Earlier attempts and plan versions remain available. |
| CA-74 | The user cancels at a retry limit. | Olivia ends the task without another attempt, commit, or push. The complete attempt history remains local. |
| CA-75 | The session ends after the user authorizes one extra attempt but before it starts. | After confirmation of resumption, exactly one extra attempt remains authorized. Resuming the session does not grant another retry or erase the history. |

### 5.8 Publication, version records, and adoption

| ID | Scenario | Observable result |
| --- | --- | --- |
| CA-76 | The product and the `stdlib` change in the same task. | The documentation agent records the Olivia commit ID and confirms its push before creating the product commit. It records the product commit ID and push outcome and completes only after both pushes are confirmed. |
| CA-77 | The Olivia commit exists locally, but its push fails. | Olivia pauses and notifies the user. No product commit is created. After confirmation and verification, the agent pushes the existing Olivia commit if it is still pending. |
| CA-78 | Olivia's push succeeded. The product commit exists locally, but its push failed. | After user confirmation and verification, the agent pushes only the pending product commit. It creates no new commits and does not repeat the Olivia push. |
| CA-79 | The connection drops after the remote accepts the product commit but before the agent receives confirmation. | On confirmed resumption, the agent verifies the commit on the intended remote branch, records success, and completes the task without repeating the push. |
| CA-80 | The remote state is still unavailable during recovery. | The task stays paused. Olivia reports the unresolved operation and performs no duplicate commit or push. |
| CA-81 | A product adopts a function from an existing approved Olivia commit. | The product commit includes `.olivia/stdlib.md` with the source hash, all copied `.c` and `.h` files, each source and destination path, file dependencies, and the integration task ID. No new Olivia commit is created. |
| CA-82 | Another task adds files from the same approved Olivia commit. | The record keeps the same hash and lists the full updated selection, paths, dependencies, and latest integration task ID. |
| CA-83 | A task changes the library and integrates the result. | After the Olivia push is confirmed, the agent records its commit hash and includes the completed record in the single product commit. |
| CA-84 | Publication stops after Olivia's push. Another Olivia commit appears before the task resumes. | The agent records the original task's confirmed Olivia hash. A later branch update cannot silently change the product's version. |
| CA-85 | A task changes product code without changing the library integration. | The task leaves the recorded source hash, file information, and last integration task ID unchanged. |
| CA-86 | The specialist prepares a plan for a new or improved library function. | Before requesting approval, the plan identifies the originating product, the files to copy, the code to replace, the dependencies, and the expected product impact. |
| CA-87 | The user approves the plan for product A. The library passes its tests and independent review. | Olivia integrates the approved change into A without a second adoption prompt. Product B retains its version unless its user separately approves an update. |
| CA-88 | A proposed integration would exceed the approved scope, for example by changing a validation rule the plan promised to preserve. | The affected work returns to planning and waits for approval of the revised plan. The earlier approval cannot authorize the additional change. |

### 5.9 Automatic graph validation

| ID | Scenario | Observable result |
| --- | --- | --- |
| CA-89 | At setup, `AGENTS.md` points to a guide that refers to itself. | Setup remains incomplete. Olivia identifies the file and line of the self-reference without invoking an agent. |
| CA-90 | The documentation guide contains the three-file cycle in Section 2.8. Its final condition is false for the new planning task. | Planning is blocked. The report shows all three edges, their line numbers, and the return to `guides/A.md` through the relative path. |
| CA-91 | A conditional reference in `guides/programming.md` points to a missing `database.md`. | Olivia reports the source path, line, original reference, and resolved target. Skipping the branch cannot release the task. |
| CA-92 | A reference is declared conditional but has no condition. | Validation blocks execution and identifies the instruction, its line, and the missing condition. |
| CA-93 | Two roles share a guide. A valid cached result covers the unchanged graph, but the new task activates a different branch. | Olivia can reuse the structural result. Each agent still begins at `AGENTS.md` and selects its own applicable guides. Sharing a guide produces no cycle error. |
| CA-94 | A guide gains a new reading reference between tasks. A previously valid cache entry exists. | The next task checks the entire updated graph before planning, including the new target and its descendants. |
| CA-95 | A guide is renamed during a task, breaking a reference before a correction session. | Olivia invalidates the earlier success, checks the complete graph, and blocks the correction. No retry is consumed. |
| CA-96 | Two products share an Olivia directory but use different approved `stdlib` indexes. Only the first graph has been validated. | The first result cannot authorize the second graph. Olivia validates the graph with the second product's selected index before dispatch. |
| CA-97 | The cache is unreadable, or a graph input changes while validation runs. | Olivia obtains a fresh, complete result for the current inputs. If it cannot do so, execution remains blocked. |
| CA-98 | A broken reference is fixed after a task was blocked with one extra attempt authorized. | Olivia revalidates the complete graph, shows the pending step and saved counters, and waits for confirmation. Exactly one extra attempt remains available. |
| CA-99 | A graph error interrupts publication after Olivia's push was confirmed. The user confirms resumption after the fix passes validation. | A fresh documentation session verifies Git state and performs only pending operations. It does not repeat the confirmed push or create another Olivia commit. |
| CA-100 | After successful setup, `AGENTS.md` becomes unavailable before the first planning session. | Olivia reports the configured root path and holds the request. Once the root is restored, validation passes, and the user confirms resumption, the planner receives only the original prompt as task input. |
