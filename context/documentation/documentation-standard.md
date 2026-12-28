# Olivia documentation standard

Use this guide to plan, write, and review Olivia documentation. Identify
the reader and the question they need answered. Open with the answer or the
outcome they can expect. Apply the conventions below without consulting
external guides.

## Choose a structure with Diátaxis

Choose one primary purpose for each page or self-contained section. A README
can combine an introduction, a first task, and links to local guides. Keep
detailed reference material separate from step-by-step instructions.

| Reader's goal | Format | Suggested outline | Example title |
| --- | --- | --- | --- |
| Learn by doing | Tutorial | Learning goal, setup, guided steps, checkpoints, recap | Write your first Olivia guide |
| Complete a task | How-to guide | Outcome, prerequisites, steps, verification, troubleshooting | Add a documentation rule |
| Look up a fact | Reference | Scope, entries by subject, defaults, exceptions | Guide discovery rules |
| Understand a decision | Explanation | Question, context, alternatives, trade-offs, consequences | Why Olivia loads guides on demand |

For a specification, use the reference format for the contract. Explain
the rationale in a separate section so readers can identify which
statements govern behavior.

## Write and format consistently

These conventions adapt the Google developer documentation style guide
for Olivia.

### Language and procedures

- Address the reader as "you" in instructions. Use active voice and name
  the component responsible for each behavior.
- Use one term for each concept. Define unfamiliar abbreviations on first
  use. Use American spelling in English prose.
- Start each step with an action verb. Put conditions and warnings before
  the action they affect. Describe how to check the result.

### Markdown formatting

- Give each standalone page one `#` title. Use sentence case for headings
  and preserve proper names. Nest sections one level at a time.
- Number ordered steps. Use bullets for independent items and tables for
  comparisons or repeated fields.
- Put paths, commands, identifiers, and literal values in backticks. Use
  bold for interface labels. Preserve exact spelling and capitalization.
- Label fenced code blocks with the language or shell. For commands, state
  the working directory and explain placeholders. Keep expected output
  separate from the command.

### Example of how to check which guides load

After adding a documentation guide, run this PowerShell command from the
repository root to see which guides the agent will read.

```powershell
Get-ChildItem -LiteralPath context/documentation -File -Filter '*.md' |
    Where-Object Name -ne 'index.md' |
    Select-Object -ExpandProperty Name
```

Check that the list includes the new guide exactly once and excludes
`index.md`. If the guide is missing, check its extension and confirm that
it sits directly in `context/documentation/`.

## Document architecture with arc42

Choose the sections that answer the reader's architecture questions.
For a single decision, record the context, alternatives, decision, and
consequences.

| Section | What to record |
| --- | --- |
| Introduction and goals | Stakeholders, system purpose, and the most important quality goals |
| Constraints | Technical or organizational limits on the design |
| Context and scope | System boundary, external actors, and exchanged data |
| Solution strategy | Key design choices and the goals they support |
| Building blocks | Components, responsibilities, interfaces, and dependencies |
| Runtime view | Interactions in a representative success or failure scenario |
| Deployment view | Where components run and how they communicate |
| Crosscutting concepts | Shared policies such as error handling and logging |
| Architecture decisions | Alternatives considered, reasons, and consequences |
| Quality requirements | Scenarios with observable, measurable acceptance criteria |
| Risks and technical debt | Known limitations, impact, and possible mitigations |
| Glossary | Project-specific terms and their meanings |

## State verifiable requirements

Use the project's [normative language guide](normative-language.md) for
RFC 2119 keywords. Reserve uppercase keywords for requirements,
recommendations, and permissions. In ordinary instructions, use the
imperative. For each requirement, identify the actor, the condition, and
the observable result.

| Purpose | Example |
| --- | --- |
| Instruction | Place the guide in `context/documentation/`. |
| Requirement | After reading the documentation index, the agent MUST read every other `.md` file directly in `context/documentation/` before drafting the document. |
| Recommendation | A guide SHOULD illustrate exceptions with an example. |
| Permission | A README MAY combine multiple documentation formats in separate sections. |

For implementation-defined behavior, identify the choice left open and
document what each implementation does. Label proposals separately from
verified current behavior.

## Review before delivery

- Check that the intended reader can find the answer or complete the task.
- Verify paths, examples, defaults, and commands against the project sources.
- Include a way to check success for each procedure.
- Confirm that a reviewer can test each requirement.
- Identify assumptions and unverified details.
