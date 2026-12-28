# Coding guide index

Use this index before you write, review, or optimize C23 source files,
headers, or tests in Olivia. If you also change how the code builds or
how CTest runs the tests, follow the [build index](../build/index.md).

## Load the guides

1. List the `*.md` files directly in `context/coding/` from the repository
   root. Exclude `index.md` and skip subdirectories.
2. Read every file in the list. If the list is empty, continue with the task.
3. Inspect the affected module, its callers, tests, and build target. Identify
   the contracts the change needs to preserve and how often the code runs.

## Check the change

Build the affected targets and run focused tests when available. Check
public headers in isolation and exercise failure paths as well as successful
calls. For performance changes, compare the same workload before and after
the change. Report which checks ran and what remains unverified.

## Add a guide

1. Create a `.md` file directly in `context/coding/`.
2. State when the guide applies. Use examples to clarify exceptions.
3. Repeat the listing step and confirm that your file appears exactly once.

The next coding task will include the guide without changes to this index
or `AGENTS.md`.
