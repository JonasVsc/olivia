# Review guide index

Use this index to prepare or perform a review of C23 code, tests, or
CMake changes. The [agent guide](../../AGENTS.md#verify-the-result)
defines when an author should request independent review.

## Load the guides

1. List the `*.md` files directly in `context/review/` from the repository
   root. Exclude `index.md` and skip subdirectories.
2. Read every file in the list. If the list is empty, continue with the task.
3. Follow the [coding index](../coding/index.md) for C code and tests,
   the [testing index](../testing/index.md) for test coverage and results,
   and the [build index](../build/index.md) for CMake and CTest changes.
   Apply each index that fits the change.

## Check the review

Confirm that the findings and test results refer to the same revision
or working tree changes. Identify any checks the reviewer could not run.
If the patch changed during review, recheck the affected parts.

## Add a guide

1. Create a `.md` file directly in `context/review/`.
2. State when the guide applies. Use examples to clarify exceptions.
3. Repeat the listing step and confirm that your file appears exactly once.

The next review task will include the guide without changes to this index
or `AGENTS.md`.
