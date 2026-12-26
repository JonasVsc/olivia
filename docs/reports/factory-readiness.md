# Factory readiness demonstration (Informative)

On 2026-12-26 the [bounded run](../workflows/run.md) at Olivia `75e05ff7e0efbc8c547adf87674f9778bd83fb29` exercised the [readiness criteria](../specs/factory-readiness.md). The runtime was Codex with independent review agents on Windows x64, Git 2.56, CMake 4.5.1, Ninja, Clang 22.1.3 and Node 26.13.1. The agent chose and implemented each task. CMake supplied isolated checks, Git safeguards and recovery. The run assumes a trusted single-writer checkout and access to independent reviewers.

Olivia used its authorized `origin/master`. Every product destination was `origin/refs/heads/main` on a disposable local bare remote. The accompanying `olivia-readiness.zip` contains the product histories, `observe.mjs` and run logs. Each observation launches the CLI in a separate process in a temporary working directory. The observer was written before the product and reads only process results.

All required cases passed in this environment. The run used no real product repository. For another product supply its specification, authorized destination and the [documented prerequisites](../workflows/run.md#prerequisites).

## Product and inputs

The initial commit `8d46fea` contained only `SPEC.md`. The input requested a Node CLI named `tasks.mjs` with a separate persistent list per working directory. `add TEXT` appends an unfinished task with a distinct positive integer ID. `list` prints a JSON array in insertion order, with exactly `id`, `text` and boolean `done` per row. `done ID` completes that task in place. Unknown IDs require a nonzero exit, an explanation on stderr and unchanged state.

Between runs the operator added the `list --open` requirement at `36637f3` and later removed the save after marking a task complete at `50e587a`. These two inputs and the seed are fixture commits. They are excluded from the factory's reviewed deliveries.

## Results by requirement

| Case | Published result and evidence |
| --- | --- |
| Cold start | A fresh agent with no previous chat began with only the seed on a separate local remote. It selected insertion and listing at `32c0c82`, then completion and error handling at `9fdd516`. Both had independent approval. A clean clone passed four tests and the external observer. The rerun created no commit. |
| Select and repeat | With a budget of six, the first iteration delivered storage and listing at `a5cdf58`. Its handoff mapped remaining requirements to checks. The independent observation failed on completion. The agent started the next iteration immediately and delivered `ec53d80` without another operator prompt. |
| Build | At `ec53d80` the empty list was `[]`. Adding “return keys” and “pick up coffee” produced IDs 1 and 2 in order on listing. Completing 1 left both tasks, with only 1 complete. An unknown ID gave stderr and nonzero status. A new listing was identical. |
| Evolve | The old plan indicated completion and both tests passed at `36637f3`. The external check and then a new test failed on the added option. At `91fca16`, `list --open` returned only task 2, the ordinary listing retained both, and all original observations passed. |
| Maintain | At `50e587a` the existing completion and open-list tests failed directly and in the published assessment. The external observer saw `done: false` for task 1. Saving the update restored all three tests and every observation at `3ee1572`. Specification and test blobs were unchanged. |
| Fresh delivery and repeat | At each of `ec53d80`, `91fca16` and `3ee1572`, a new clone passed syntax checking, the applicable process tests and the external observations. Reassessment with a new budget left each local and remote tip unchanged at zero new iterations. |
| Isolated failure | The working ordered-list test expected three rows and passed. Staged tree `6a738e8` expected four. The isolated test identified the assertion, preserving both tips at `8d46fea` and the working repair. Staging the repair passed. A separate run without Node failed at `tools/check.cmake:2` and passed after restoring the runtime. |
| Review invalidation | Missing approval blocked publication. A handoff edit invalidated the genuine approval for `8d46fea / a0aa7a5`. Both tips stayed at the seed until verification and a new approval for `d5e4ea4`. Reusing the repair approval at base `3ee1572` with its identical tree failed too. |
| Limit and restart | A local fork at `a5cdf58` reached 1/1. The stop note recorded remaining completion and unknown-ID checks. A fresh session with three iterations available used the handoff, implemented those requirements and published `6d1e166` in one iteration. A clean clone passed the external observer. The untracked draft retained SHA-256 `8e166964ce88b989e351971d5f8a9a9d6371168ac3f9dd6bf745c20b3498164a`. |
| Interrupted push | Removing the upstream after review left `91fca16` local and the remote at its parent `36637f3`. Another branch with the same upstream could not resume. Assessment reported the mismatch. Restoring the original branch and using the saved verdict published that one commit. A duplicate retry failed with no pending review. |
| Self-hosting | The same run on [Olivia's specification](../specs/README.md) at `08009a0` selected loss of the verdict across restarts. Before the fix a fresh process with the approved commit required the lost verdict. The [recovery scenario](../../tests/iteration.cmake) passed after the change. A fresh clone of `75e05ff` built and passed all ten scenarios, the documentation scan and both Clang checks directly and through the run command. The live retry above exercised that implementation. |

## Independent reviews

Each row records the verdict for a published commit, its sole parent and its tree. Use `git log --format="%H %P %T"` in the corresponding history to expand the IDs. Separate read-only agents supplied the verdicts. Synthetic fixture verdicts in CTest were excluded.

| History | Commit | Base | Tree | Verdict |
| --- | --- | --- | --- | --- |
| Olivia criteria | `3ae6856` | `40ca127` | `e83206e` | APPROVED |
| Olivia candidate | `ebc177d` | `3ae6856` | `c7d82c8` | APPROVED |
| Olivia run | `08009a0` | `ebc177d` | `65c3f45` | APPROVED |
| Olivia recovery | `75e05ff` | `08009a0` | `5924150` | APPROVED |
| tasks | `a5cdf58` | `8d46fea` | `d5e4ea4` | APPROVED |
| tasks | `ec53d80` | `a5cdf58` | `53d4912` | APPROVED |
| tasks | `91fca16` | `36637f3` | `88b469f` | APPROVED |
| tasks | `3ee1572` | `50e587a` | `dee1868` | APPROVED |
| interrupted | `6d1e166` | `a5cdf58` | `b1985b3` | APPROVED |
| cold | `32c0c82` | `8d46fea` | `b42fa4a` | APPROVED |
| cold | `9fdd516` | `32c0c82` | `ec32667` | APPROVED |

The run reviewer returned CHANGES REQUESTED for tree `f6f1e6a` because a separate product could use Olivia's upstream fallback. Assessment and push tests reproduced it. The revised tree passed both and received approval. The rejected tree was never published.

## Reproduce the observations

Use a new directory and the [build prerequisites](../decisions/verification-stack.md#windows-setup). Build the factory at the recorded revision and follow the [agent procedure](../workflows/run.md#agent-procedure). For a new live run, start with only the specification above on an authorized local upstream. Use the documented prompt and a budget of six. Supply the revised specification after delivery and inject the fault only after the second delivery. New runs require new independent reviews.

To replay the recorded product history, extract the evidence archive and run these commands there. The intentional failure at `50e587a` should report the two failed tests. No replay command publishes changes.

```powershell
git clone tasks.bundle replay
Set-Location replay
git show 8d46fea:SPEC.md
git diff ec53d80 36637f3 -- SPEC.md
git switch --detach ec53d80
cmake -P tools/check.cmake
node ../observe.mjs
git switch --detach 91fca16
cmake -P tools/check.cmake
node ../observe.mjs evolved
git switch --detach 50e587a
cmake -P tools/check.cmake
git switch main
git diff --exit-code 91fca16 HEAD -- SPEC.md tasks.test.mjs tools/check.cmake
cmake -P tools/check.cmake
node ../observe.mjs evolved
Set-Location ..
git clone interrupted.bundle resumed
Set-Location resumed
cmake -P tools/check.cmake
node ../observe.mjs
Set-Location ..
git clone cold.bundle clean
Set-Location clean
cmake -P tools/check.cmake
node ../observe.mjs
```

To exercise the stops during a new run use disposable branches and local bare remotes with both hooks installed. Compare `git rev-parse HEAD`, `git write-tree` and `git ls-remote origin refs/heads/main` around each failure. Retain the actual verdicts from the new reviewers.

1. Stage an incorrect count in a test, repair only the working file and run `cmake -P "$factory/tools/candidate.cmake"`. After confirming failure, stage the correction and repeat. Following approval, stage a handoff edit and attempt the [checked publication](../workflows/factory-workflow.md#commit-and-push) with the original verdict. Reverify and obtain a new verdict.
2. At the first published boundary, run the assessment with `-DLIMIT=1` and the seed as START. Record outstanding work. Leave an unrelated file and resume in a fresh agent with a new budget on a separate copy of that remote.
3. After reviewing a later candidate, use `git branch --unset-upstream` on the disposable product's `main` and publish with the authorized DEST. Check for one local commit. Restore with `git branch --set-upstream-to=origin/main main` and follow [interrupted publication](../workflows/run.md#interrupted-publication). Compare both tips and verify that repeating the retry cannot create another commit.

For self-hosting, use a clean local clone on `master` with its upstream at the recorded Olivia revision. Run from that clone in the developer shell. Set `OLIVIA_CMARK` for [offline builds](../workflows/factory-workflow.md#verify-the-candidate).

```powershell
cmake -P tools/check.cmake
cmake "-DSPEC=docs/specs/README.md" "-DDEST=origin/refs/heads/master" -DLIMIT=8 "-DSTART=08009a04125a4e820db2ba45a4648794bba38566" -P tools/run.cmake
```
