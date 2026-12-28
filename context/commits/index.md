# Commit guide index

Use this index before you create a commit or write, edit, or review a
commit message.

## Load the guides

1. List the `*.md` files directly in `context/commits/` from the repository
   root. Exclude `index.md` and skip subdirectories.
2. Read every file in the list. If the list is empty, continue with the task.
3. Inspect the changes and apply the relevant rules to the commit message.

## Check the commit message

Run the appropriate command from the repository root. Replace `<commit>`
with the commit ID or a revision such as `HEAD`.

| Task | Command | What to check |
| --- | --- | --- |
| Prepare a new commit | `git diff --cached` | The changes staged for the next commit |
| Review an existing commit | `git show <commit>` | The recorded message and changes |

An empty staged diff means Git has no staged changes to describe. If the
user requested a draft for unstaged changes, inspect the relevant files
and identify the draft as a proposal.

Check that the message describes the intended changes, explains any
incompatibility, and leaves out unrelated work.

## Add a guide

1. Create a `.md` file directly in `context/commits/`.
2. State when the guide applies. Use examples to clarify exceptions.
3. Repeat the listing step and confirm that your file appears exactly once.

The next commit task will include the guide without changes to this index
or `AGENTS.md`.
