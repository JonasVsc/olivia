# Publishing a factory iteration (Informative)

Publication is a separate outcome. Start only with a completed candidate and the original authorization. Respect limits on Git operations. Stop for read-only work, incomplete tasks, empty changes, failed checks or missing evidence.

## Enable documentation checks

Confirm that the current verifier is built in `build/` and both tracked Git hooks are active and executable. Inspect `git config --get core.hooksPath` and `git rev-parse --git-path hooks`. Preserve custom hooks by integrating both checks. For Olivia without custom hooks use `git config --local core.hooksPath .githooks`.

The pre-commit hook checks the actual index. Pre-push checks each outgoing tip, which may differ from `HEAD`. Both run `build/olivia verify` on working files and on temporary snapshots with private indexes. Missing executables, checkout failures and verification errors block publication. Git skips disabled hooks. Never bypass them.

## Verify the candidate

Check that the author staged only task changes and the updated handoff. Inspect `git diff --cached` and run `git diff --cached --check`. Preserve unrelated work. Require the successful `Verified <base> <tree>` result from the candidate command and the matching record at `git rev-parse --git-path olivia-verified`.

The candidate command uses a private index to check the staged snapshot with the existing verifier before generated files can mask broken links. It then runs the staged `tools/check.cmake` in isolation. Olivia builds its own verifier, checks documentation and the context graph, runs CTest and checks formatting and static analysis. Set `OLIVIA_CMARK` to the absolute path of a verified cmark source directory for offline builds. Use trusted inputs and one writer per checkout. Isolation separates file versions without sandboxing commands.

## Independent review

Require a separate, read-only review by an agent that did not contribute to the candidate. It covers `git diff <base> <tree>` including the handoff, the acceptance criteria and test results. Require the reviewer's exact `APPROVED <base> <tree>` with both full IDs. The script compares IDs and cannot authenticate a reviewer. Never derive a verdict from Git state.

A rejection, missing reviewer, failed verification or changed pair blocks publication. A correction goes to a fresh author chat, followed by fresh verification and independent review.

## Commit and push

Confirm that the branch, URL and upstream are authorized. Use the `origin/master` fallback only for Olivia's own `master` without upstream configuration. For an authorized factory publication, run from the product root with the literal approval and commit message. Use Olivia's absolute checkout for `$factory`. Pass the original `DEST` for bounded runs so the approval survives interruption.

```powershell
cmake "-DREVIEW=APPROVED <base> <tree>" "-DMESSAGE=feat(factory): describe the outcome" "-DDEST=origin/refs/heads/main" -P "$factory/tools/publish.cmake"
```

The command checks the verified pair, commits once, checks the sole parent and committed tree, pushes that commit by ID and confirms the remote tip. The hooks receive `OLIVIA_REVIEW` for that run. Ordinary Git operations retain the documentation checks. The command attempts publication. Never invoke it for a local-only request.

If the destination cannot be resolved or the remote tip differs from the reviewed base, keep any commit local. Never force-push. Report failures with both tips if known. Keep the checkout and verification record for a retry.

## Recovery

For a push-only retry after resolving the blocker, use the original approval with `-DPUSH_ONLY=ON` instead of `-DMESSAGE=...`. For interrupted bounded runs, first compare the local and remote tips. If they already match, report the confirmed revision and stop. Otherwise check the branch, original authorization, upstream, URL, `git log -1 --format="%H %P %T"` and saved record at `git rev-parse --git-path olivia-pending`.

Retry only when the remote tip is the sole parent, the stored approval covers that parent and tree and the original destination remains authorized. In the same checkout run the command below with the original destination. Missing or inconsistent evidence blocks recovery. Never commit again to fix a push.

```powershell
cmake -DRESUME=ON "-DDEST=origin/refs/heads/main" -P "$factory/tools/publish.cmake"
```
