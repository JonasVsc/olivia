# One factory iteration

An iteration takes a product specification, the current request, the repository and the previous handoff. It ends with one outcome and a handoff for the next iteration.

## Task and verification

1. Olivia **must** follow the current request. When the user leaves the choice open, Olivia **must** select one unblocked task after comparing the plan with the specification, implementation and tests.
2. Olivia **must** identify the task’s acceptance criteria, preserve unrelated work and verify the result. A failed or incomplete check **must** block publication until the problem is resolved and the check passes.
3. The handoff **must** record the outcome, verification evidence, outstanding blockers and next suggested task. For read-only requests, Olivia **must** give the handoff in chat. For changes, Olivia **must** include the updated handoff in the reviewed tree.

## Independent review

The **base** is the commit the iteration builds on. The **tree** is the complete staged snapshot, including the handoff. An independent agent that did not contribute to the change **must** review the exact difference between them against the task, acceptance criteria and verification results.

Approval applies only to that base and tree. A missing verdict, a request for changes or a change to either object **must** block publication. After changing the candidate, Olivia **must** repeat verification and independent review. Passing checks alone **must not** authorize publication.

## Publication

Olivia **must** respect user limits on Git operations. Read-only work, an incomplete task or an iteration without changes **must not** create a commit or push.

For an approved change, Olivia **must** create one commit whose sole parent is the reviewed base and whose tree is the reviewed tree. The [documentation checks](documentation-verification.md#publication) apply independently at commit and push time.

Olivia **must** push only that commit to the current branch’s upstream. For Olivia’s `master` without an upstream, the destination is `origin/master`. If the destination is unclear or the remote tip differs from the reviewed base, Olivia **must** keep the commit local and report the blocker. Olivia **must not** force-push.

A push retry **must** check that the existing commit still matches the approval and **must not** create another commit. Olivia **must** confirm the remote contains the commit before reporting success, then report the commit, destination and review verdict and stop.

## Acceptance cases

Start each case with a local branch and its upstream at the same base. Stage a verified change and its handoff. Unless a case says otherwise, an independent reviewer approves that pair.

| Change | Observable outcome |
| --- | --- |
| None | Exactly one new commit has the approved parent and tree. Both branches point to it. |
| Break a working documentation link before committing. | Verification reports the link. Both tips and the index stay unchanged. |
| Omit approval or return `CHANGES REQUESTED`. | No commit or push. |
| Stage a valid edit to the handoff after review. | The original approval fails. Reverification and approval of the new tree allow publication. |
| Present the same tree on another base or push a commit with another parent. | The original approval fails. The remote stays unchanged. |
| Leave an earlier unpublished commit between the remote and the approved change. | The push fails. The earlier commit stays local. |
| Remove the upstream on a branch other than `master`. | One local commit remains. Restoring the upstream and retrying with the same approval publishes that commit. |
| Configure an unresolved upstream or multiple merge branches on `master`. | The commit stays local even if `origin/master` points to the reviewed base. |
