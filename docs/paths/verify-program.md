# Programming verification (Informative)

Review read-only in a fresh chat. You must be independent of the authors. Obtain the task, acceptance criteria, relevant requirements, check results and full base and tree IDs. If evidence or independence is missing, report the blocker.

Inspect `git diff <base> <tree>` including the handoff. Confirm the isolated verification record at `git rev-parse --git-path olivia-verified` matches the pair for factory work. Check scope, correctness, regressions, complexity, edge cases, missing coverage and any weakening of verification. For C, check bounds, ownership, failure cleanup and relevant Clang and sanitizer results.

Run applicable tests against that exact tree in isolation. Report commands and results. For a factory candidate return `APPROVED <base> <tree>` with full IDs only if all required checks pass. Otherwise return `CHANGES REQUESTED` with locations and actionable findings. Never approve an unseen revision.

Stop without editing or publishing. Corrections need a fresh author chat. Any change to either ID requires verification and independent review again.
