# Compare performance

Use this guide to determine whether a change improves a specific workload
while preserving the expected result.

## Define the comparison

1. Choose a representative input and a metric with units. Specify where
   measurement starts and stops. Record the input size, settings, and
   random seed when applicable.
2. Identify the baseline and candidate revisions, including local edits.
   Keep the hardware, operating system, compiler, flags, and workload
   fixed except for the variable you want to measure. For runtime
   comparisons, use [optimized builds](../build/cmake.md#choose-build-settings)
   and check the actual compiler options.
3. Verify both outputs against the same contract. If either fails, report
   the mismatch before drawing any performance conclusion.

## Measure the workload

| Question | What to measure |
| --- | --- |
| How long does startup take? | Start a fresh process for each sample. Use the same readiness signal and record cache conditions. |
| How much does a repeated operation cost? | Warm up both versions. Time batches with a monotonic clock and divide elapsed time by the operation count. Use the result so the compiler cannot discard the work. |
| How smooth is a frame sequence? | Replay the same scene and inputs after warm-up. Report the median and 99th percentile of individual frame times in milliseconds. Separate processor work, graphics work, and waits. |
| How much work does a rebuild trigger? | Run the [incremental build checks](../build/cmake.md#check-incremental-builds). Compare each case separately, including compilation and linking. |

Repeat each case and alternate the order of the two versions to reduce
the effect of drift. Restore the same starting state before each run.
Check allocation counts and peak memory when storage changes. If work
moves from a frame loop to startup, measure both phases separately.

## Report the result

Record the working directory, commands, environment, workload, warm-up,
run count, and samples per run. Give both values in the same units, show
the spread across runs, and identify any unmeasured costs. If the observed
difference falls within normal variation, report the result as inconclusive.

For example, suppose five runs of the same batch take 9.8 to 10.2 ms on
the baseline and 9.8 to 10.1 ms on the candidate. A drop in the median
from 10.0 to 9.9 ms alone gives too little evidence to claim a speedup.

To publish an Olivia comparison, follow the
[instructions and template](../../docs/benchmarks/README.md#add-a-report)
in `docs/benchmarks/`.
