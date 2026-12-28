# Plan a change

Write a plan when the user asks for one or when dependencies, risks, or
open questions affect the order of work. For a routine edit, a short
description of the change and its check is enough.

## Draft the plan

1. State the outcome in terms the user can verify. Include constraints
   and any boundaries that affect the approach.
2. Inspect the relevant files and examples. Separate what you confirmed
   from assumptions. If a decision depends on missing evidence, put the
   check that resolves it before the dependent step.
3. Order the steps by dependency. Start each step with an action, name
   the affected files or components, and describe the expected result.
4. Pair each outcome with the smallest check that demonstrates it. Include
   documentation and independent review when the
   [agent guide](../../AGENTS.md#verify-the-result) calls for them.

If the user asks only for a plan, deliver it with any open questions and
leave the proposed changes unimplemented.

## Example plan

Suppose contributors need guidance on writing code examples. Agents
should load that guidance during documentation tasks without changes
to the discovery rules.

1. Check the [documentation index](../documentation/index.md) and existing
   guides for a section on code examples.
2. Extend that section if it exists. Otherwise, create
   `context/documentation/code-examples.md`. Include a sample command,
   its working directory, and the expected output.
3. Run the command from that directory and compare the actual output
   with the example. Follow the
   [listing procedure](../../README.md#add-a-documentation-guide) and
   confirm that the edited or added guide appears exactly once.

## Keep the plan current

When a check changes an assumption, revise the remaining steps and explain
the impact on the outcome. Mark a step complete only after checking its
result. Keep proposed work out of the
[completed task log](../documentation/project-tasks.md#decide-what-belongs).
