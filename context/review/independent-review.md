# Independent review

Use this workflow to check a change against the user's requirements.
The author owns the implementation, regression tests, and fixes. The
reviewer inspects the patch, runs tests, and reports evidence. If the
user asks you to review an existing patch, start as the reviewer.

## Prepare the handoff as the author

1. Run your own focused checks. Pause edits to the files under review
   so the reviewer can inspect and test the same change.
2. Give the reviewer the user's goal, constraints, acceptance criteria,
   and any setup details needed to run the checks. Identify the base and
   head revisions or the working tree and its baseline. Include relevant
   new files and distinguish unrelated local changes.
3. Start one reviewer subagent with a fresh conversation. If the launcher
   exposes `fork_turns`, set it to `none`. Ask the reviewer to inspect the
   patch and run tests following [`AGENTS.md`](../../AGENTS.md) and the
   [review index](index.md).
   Leave out your reasoning, conclusions, and prior test verdicts so the
   reviewer can form an independent judgment.

If a separate reviewer or a fresh conversation is unavailable, use the
review steps below in a separate pass and label it a self-review.

## Review the change

1. Read the requirements and relevant contracts. Derive expected results
   before reading the test assertions.
2. Inspect the full change, including staged, unstaged, and new files in
   scope. Trace affected callers and compare behavior with the baseline.
   Look for a case that would expose an incorrect implementation even if
   the supplied tests pass.
3. Build and run the relevant tests yourself in a separate build directory.
   Check which tests ran. Use a scratch directory for extra probes. Leave
   the shared sources, tests, Git index, and commits unchanged. Do not
   delegate another review.
4. Report confirmed findings in order of impact. For each, give the file
   and line, triggering input or condition, expected and actual behavior,
   and a way to reproduce the problem. Separate open questions and gaps
   in coverage from confirmed defects.
5. Record the revision or files reviewed, commands, configuration, test
   counts, failures, and skipped or blocked checks. If you found no defects,
   say so and identify any remaining uncertainty.

## Example of an independent check

The [motion test](../build/cmake.md#build-and-test-the-motion-example)
updates one of two positions. A guard that rejects `count >= view.capacity`
would pass that test but reject a valid full batch.

Run the [exact-capacity case](../coding/c23-style.md#expected-results)
with `count` and `capacity` both set to `2`. Check that `motion_step`
returns `true` and changes the positions from `{1, 4}` to `{2, 2}`.

## Resolve findings as the author

1. Check each finding against the contract and reproduce it when possible.
   Explain any disagreement with evidence.
2. Fix confirmed defects and add a regression test when appropriate.
   Rerun the affected checks and ask the reviewer to verify the fixes.
3. Report the final results, unresolved issues, and any changes made since
   the last independent review.
