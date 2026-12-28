# Testing guide index

Use this index when you design, run, debug, or review tests in Olivia.

## Load the guides

1. List the `*.md` files directly in `context/testing/` from the repository
   root. Exclude `index.md` and skip subdirectories.
2. Read every file in the list. If the list is empty, continue with the task.
3. Identify the behavior under test, its contract, and the existing cases.
   Follow the [coding index](../coding/index.md) for C23 test code and the
   [build index](../build/index.md) for CMake targets and CTest registration.

## Check the result

Confirm that the intended tests ran and that their checks cover the
behavior you claim. Report failures, skipped cases, and gaps in coverage.

## Add a guide

1. Create a `.md` file directly in `context/testing/`.
2. State when the guide applies. Use examples to clarify exceptions.
3. Repeat the listing step and confirm that your file appears exactly once.
