# Record a completed C23 task

Use this guide when delivering work on the [Olivia C23 project](../../docs/README.md).
Keep current project documentation in `docs/` and task records in
`docs/tasks/`. For [benchmark reports](../../docs/benchmarks/README.md),
summarize the finding in the related task and link to the full measurements.
The author records one verified outcome per task, regardless of how many
commits or review rounds it took.

## Decide what belongs

| Work | Action |
| --- | --- |
| A completed change to Olivia's C23 implementation, public headers, project tests, or actual build | Record the outcome and its evidence. |
| A project manual that documents verified software behavior | Include it with the change it explains, or record it separately if it was the deliverable. |
| Agent instructions, `context/` guides, scratch examples, repository housekeeping, or maintenance of the log itself | Skip it. |
| Plans, unfinished work, or a review, commit, or push of an existing task | Skip it. |
| A mix of project and unrelated work | Record only the project outcome and its supporting evidence. |

For example, a CMake target that builds an Olivia library belongs in the
log. A CMake snippet tested in a scratch directory for a guide does not.

## Add a record

1. Verify the outcome against the request and resolve any required review.
   If you cannot verify the main outcome, report the gap and leave the
   task out of the completed log.
2. Compare the [C23 specification](../../docs/specification.md) with the
   implementation and tests. Revise affected sections in place, remove
   obsolete claims, and add sections for new public interfaces. Describe
   inputs, observable results, failure conditions, and how to verify them.
   Keep proposals and change history out of the specification. Update
   the [project overview](../../docs/README.md) and link any new pages.
3. Check the [task log](../../docs/tasks/README.md) for an existing entry
   for this outcome. If it already exists, correct any omissions in place.
   For a new task, increment the highest number in the log or its directory.
   Start at `001` and use at least three digits. Never reuse a number or
   renumber published tasks.
4. Create `docs/tasks/NNN.md`, replacing `NNN` with that number. Use the
   template below. Link files relative to the record. Include the actual
   command, working directory, and observed result for each check, or
   describe a reproducible manual check. Identify any remaining limits.
5. Append a bullet under **History** in `docs/tasks/README.md`. Link
   `Task NNN` to `NNN.md`, then give the completion date in `YYYY-MM-DD`
   format and the short outcome from the record. Replace the empty-state
   sentence when adding the first task.
6. Open the record from the log. Confirm that the number appears once,
   the links resolve, and the evidence supports the outcome. For later
   behavior changes, add a new record and link the earlier task.

## Record template

Replace the prompts with project-specific facts. Keep the observed results
in the record even when you also link to a test report.

```markdown
# Task NNN — Short outcome

Completed on YYYY-MM-DD.

## Outcome

State the goal and the observable result. Link the affected project files.

## Verification

Describe the setup, checks, expected results, and actual results. Include
test names and pass counts when applicable. Note any unverified cases.

## Documentation

Link the project page or section that explains the delivered behavior.
```
