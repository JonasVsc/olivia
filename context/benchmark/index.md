# Benchmark guide index

Use this index when you design, run, or review a benchmark or verify a
performance change in Olivia.

## Load the guides

1. List the `*.md` files directly in `context/benchmark/` from the repository
   root. Exclude `index.md` and skip subdirectories.
2. Read every file in the list. If the list is empty, continue with the task.
3. Identify the workload, the metric, and the baseline. If you change C23
   code or build rules, also follow the [coding index](../coding/index.md)
   or [build index](../build/index.md) as applicable.

## Check the comparison

Check that another reader can reproduce both runs, verify the output, and
judge the difference against run-to-run variation. State which costs you
could not measure.

## Add a guide

1. Create a `.md` file directly in `context/benchmark/`.
2. State when the guide applies. Use examples to clarify exceptions.
3. Repeat the listing step and confirm that your file appears exactly once.
