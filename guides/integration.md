# C23 integration and review

## Approval and discovery

Look up the product's approved commit in `.olivia/stdlib.md`. For a pinned
product, inspect `stdlib/index.md` at that exact Olivia commit. Use the
configured checkout for discovery if there is no approved revision.
Discovery grants no permission to copy files. For an existing version, record
the full Git hash and the complete intended selection in the plan. Keep any
still-needed earlier functions in that selection.

For a proposed library change, identify the originating product, code being
replaced, call sites, all files and dependencies, expected behavior and tests.
Adoption within that scope follows the approved library plan and independent
library review. A different scope or version needs a new decision.

## Authoring rules

Keep implementations and headers in `stdlib/`, exclusively in C23. Keep
tests and build artifacts outside that tree. Markdown there documents the
library. Use UTF-8 and LF, and portable case-distinct relative paths whose
components start with a letter, digit or underscore and use only ASCII
letters, digits, underscores, dots and hyphens. Avoid device names, trailing
dots, links and junctions.

Use self-contained guarded headers. Specify ownership, bounds, nullability
and failure behavior. Check sizes before arithmetic or allocation. Release
each resource once on every exit. Compile in strict C23 mode, for example
with `clang -std=c23 -pedantic-errors -Wall -Wextra -Werror`, and run the
library tests, including boundary and failure cases. Use AddressSanitizer
for memory and buffer changes where supported.

## File selection

The selected roots are the complete set of required Olivia-relative file
paths, for example `stdlib/quantity.h`. The integrator takes their transitive
closure under two rules.

1. A same-directory, same-stem `.c` and `.h` form one unit. A header-only
   implementation has no companion. Keep optional implementations separate.
2. Use literal `#include "helpers/bounds.h"` for library dependencies,
   resolved from the including file inside `stdlib/`. Every such include
   counts, even inside a conditional. Avoid optional local includes. Reserve
   angle brackets for standard C headers. Do not use computed includes,
   embedded files, absolute paths or dependencies on external include paths.

For example, `quantity.c` including `helpers/bounds.h` brings in both
quantity files and both bounds files when those pairs exist. It excludes
unrelated files. The managed copy preserves the source subtree below
`vendor/olivia/`. Keep other product files outside this directory.

## Integration and acceptance

Use the managed copy and replace the approved product implementations with
calls to it. Compile its required sources in the product's own build. Run the
product tests. In `.olivia/stdlib.md` verify every source, destination and
direct dependency. Following the rows gives every transitive dependency.
Check the task ID and approved commit. A newly reviewed library revision
uses `pending` until its push is confirmed. Finalization compares the copies
against that confirmed commit before recording its hash.

Review the chosen roots for relevance and the exact files and record for
completeness. In a clean product copy without Olivia, install documented
prerequisites, build, test and run the product. Reject any dependence on
the Olivia checkout, mixed revisions, surplus files or behavioral regression.
Report the failing test and whether the defect belongs to product use or
shared code. Correct shared defects at the source, rerun library tests and
obtain fresh library review before reintegration and another product review.
