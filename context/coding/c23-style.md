# C23 coding style

Use C23 for Olivia code and tests. Keep routine edits local to a module
and repeated work proportional to the active data. Preserve public contracts
and follow existing module conventions where they differ from these defaults.

## Write readable C23

- Use four spaces per indentation level, same-line opening braces, and one
  statement per line. Brace every control-flow body. Prefer early returns
  for invalid input and empty work.
- Use `snake_case` for files, functions, types, and variables. Prefix public
  names with the module name, as in `motion_step` and `motion_view`. Reserve
  `UPPER_CASE` for macros and enumeration constants. Include units where they
  matter, as in `position_m`, `dt_s`, and `size_bytes`.
- Pass state explicitly. Mark file-private functions and objects `static`.
  Use `const` for read-only access. Explain unusual constraints in comments.
- Prefer `bool` for truth values, `nullptr` for null pointers, and `constexpr`
  for named compile-time constants. Use `static_assert` for compile-time
  invariants. Check support in the target compilers and libraries. Keep
  platform extensions behind a module boundary.

## Define contracts at the boundary

- Document who owns storage, how long it stays valid, which ranges may
  overlap, and what changes on failure. Mark functions `[[nodiscard]]` when
  callers need to handle the result.
- Use `size_t` for in-memory sizes and indices. Check for overflow before
  computing allocation sizes or offsets. Check ranges before narrowing.
  For file and network formats, specify field widths and byte order and
  encode fields individually to avoid relying on struct padding.
- Validate external input in release builds too. Reserve assertions for
  internal invariants and keep side effects out of assertion expressions.
  Use `restrict` only when you can document the access rules and verify
  that every caller follows them.

## Keep rebuilds small

- Pair a module's public `.h` with a separately compiled `.c`. Include the
  matching header first in the implementation. Give each header a unique
  include guard and include its direct dependencies so it compiles alone.
- Forward-declare structs used only through pointers. Keep private layouts,
  platform headers, generated data, and frequently changing configuration
  out of shared headers.
- Define functions and lookup tables in one `.c` file by default. Use
  `static inline` in headers for small operations that benefit callers.
  Avoid including a `.c` file to share a helper.
- Track header dependencies through the compiler. Regenerate only affected
  outputs and preserve timestamps for unchanged content. A private edit
  should rebuild its object and relink the targets that depend on it.
- Reuse project build settings. For a new GCC or Clang target that supports
  C23, start with `-std=c23 -Wall -Wextra`. Use `-O0 -g` for iteration and
  `-O2 -g` for profiling. Evaluate more aggressive optimizations separately
  and preserve compatibility with the minimum supported processor.

## Keep repeated work predictable

Start with a simple procedural implementation. For code that runs every
frame, simulation tick, or audio callback, consider which work can move to
loading or initialization. Measure a representative workload before adding
a specialized path. Keep the simpler version when the difference falls
within run-to-run variation.

| Decision | Default |
| --- | --- |
| Work selection | Skip inactive items. Define when cached results expire. Batch operations only when the order permits it. |
| Data layout | Group fields in an array of structs when a loop uses them together. Consider separate arrays when it scans only a few fields across many items. |
| Allocation | Reserve storage outside critical loops, reuse buffers, and handle exhaustion before writing. Track peak usage. |
| Lifetime | Separate persistent, frame, and job storage. Reuse scratch memory only after the last consumer finishes, including work on the graphics processor. |
| Dispatch | Select a backend or callback once per batch when possible. Keep the inner loop direct. |
| Synchronization | Give parallel jobs disjoint output ranges. Keep blocking operations, synchronous logging, and avoidable waits off the critical path. |

Before vectorizing a loop, check alignment and handle short batches and
trailing elements. Where replay or networking requires determinism, preserve
simulation order, random streams, and floating-point behavior. Avoid global
fast-math flags. Compare parallel reductions and math changes with a
reference run.

## Example of a borrowed view

In this example, `motion_step` advances positions along one axis. The
caller owns both arrays. The header defines the borrowing and failure
rules so you can change the integration formula in `motion.c` alone.

### Public header (`motion.h`)

```c
#ifndef OLIVIA_MOTION_H
#define OLIVIA_MOTION_H

#include <stddef.h>

typedef struct motion_view {
    float *position_m;
    const float *velocity_mps;
    size_t capacity;
} motion_view;

// Borrow two disjoint arrays of capacity elements for this call.
// Advance the first count positions by velocity times elapsed seconds.
// A zero count succeeds without accessing either array.
// Otherwise, a null pointer or count above capacity fails without writes.
[[nodiscard]] bool motion_step(motion_view view, size_t count, float dt_s);

#endif
```

### Implementation (`motion.c`)

```c
#include "motion.h"

bool motion_step(motion_view view, size_t count, float dt_s) {
    if (count == 0) {
        return true;
    }
    if (count > view.capacity || view.position_m == nullptr ||
        view.velocity_mps == nullptr) {
        return false;
    }

    for (size_t i = 0; i < count; ++i) {
        view.position_m[i] += view.velocity_mps[i] * dt_s;
    }
    return true;
}
```

### Expected results

Start each case with positions `{1, 4}` in meters, velocities `{2, -4}` in
meters per second, capacity `2`, and `dt_s` of `0.5f`. Replace pointers as
indicated. Check the original position array after each call.

| Pointers | `count` | Return value | Positions after the call |
| --- | --- | --- | --- |
| Both null | `0` | `true` | `{1, 4}` |
| Either pointer null | `1` | `false` | `{1, 4}` |
| Both valid | `1` | `true` | `{2, 4}` |
| Both valid | `2` | `true` | `{2, 2}` |
| Both valid | `3` | `false` | `{1, 4}` |

## Verify performance changes

- **Build time.** Compare a clean build, a private implementation edit, and
  a shared header edit. Keep the toolchain, job count, and cache conditions
  comparable. Count recompiled files, include link time, and check that a
  build with no changes skips compilation and linking.
- **Frame time.** Compare optimized builds on the same hardware with the
  same scene, input, seed, and settings. Warm up, repeat, and report median
  and 99th percentile frame times in milliseconds. Separate processor work,
  graphics work, and waits. Check output equivalence and allocation counts.
  Time startup separately if work moved there.
- **Trade-offs.** Report the workload, run count, baseline, new values,
  units, and any unmeasured costs. If an optimization slows builds, isolate
  it in the affected module and compare both costs against project budgets
  when available.
