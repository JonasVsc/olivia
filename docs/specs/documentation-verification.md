# Documentation verification

Before publishing an iteration, an agent needs to know whether readers can follow local links in Olivia’s documentation and which links need repair.

## Input

Run `olivia verify` from the repository root. The command **must** check every `.md` file directly in the root and recursively under `docs/`. It **must** read the current working files, including new and unstaged changes, so it can catch links broken by a rename before a commit.

Verification **must not** modify files, change Git state, or access the network.

Olivia's [guidance graph](iteration.md#guidance-graph) has a separate `olivia context` check. Ordinary documentation may contain repeated links and cycles.

## Local links

The verifier **must** check inline Markdown links and images. It **must** ignore examples inside code spans and code blocks, URLs with a scheme such as `https:` or `mailto:`, and network paths starting with `//`.

1. Resolve relative paths from the directory containing the link. A leading `/` refers to the repository root. A fragment alone refers to the current document.
2. A local path **must** resolve to an existing file or directory inside the repository. A missing target or a path outside the repository **must** fail verification.
3. For a nonempty fragment on a Markdown file, the verifier **must** find the corresponding heading in that file. Check the target path first so a missing file produces just one error per link.

For this first version, use headings marked with one to six `#` characters followed by a space, outside code blocks. Form the anchor from the visible heading text by lowercasing it, removing punctuation except hyphens and underscores, and replacing each run of whitespace with a hyphen. For duplicate anchors, append `-1`, `-2`, and so on, taking the first unused suffix in document order.

## Result

The command **must** exit with status `0` when it completes every check without errors. It **must** exit with a nonzero status if any link fails or verification cannot finish, including when an input file cannot be read.

The verifier **must** report every broken link in one run. Each link diagnostic **must** include the source path relative to the repository root, the one-based line number, the original destination, and the reason for failure. For a read error, identify the affected path and cause.

## Publication

Before committing, the factory **must** verify both the working files and the tree selected for the commit. Before pushing, it **must** check the working files again and verify the tree of each outgoing tip. A ref deletion has no outgoing tree.

If a check cannot run or returns a nonzero result, the factory **must** block that operation. Fixing a file locally **must not** make a broken staged tree or outgoing commit eligible for publication.

## Acceptance cases

Use a repository containing only the following two files. Each block starts at line 1.

`README.md`

```markdown
# Olivia
[Run checks](docs/guide.md#run-checks)
[Guide](docs/guide.md)
```

`docs/guide.md`

```markdown
## Run checks
[Home](../README.md)
[This section](#run-checks)
```

Apply each change independently to the original files.

| Change | Expected result |
| --- | --- |
| None | Exit `0` with no broken links. |
| Delete `docs/guide.md`. | Exit nonzero and report the missing file at `README.md` lines 2 and 3. |
| Rename the heading to `## Run tests`. | Exit nonzero and report missing anchors at `README.md` line 2 and `docs/guide.md` line 3. The file-only link still passes. |
| Append a second `## Run checks` heading and a link to `#run-checks-1` in the guide. | Exit `0`. |
| Add an HTTPS link in the prose and put a broken local link inside a fenced code example. | Exit `0` without a network request. |
| Restore both files after a failure and rerun without staging. | Exit `0` with no stale errors. |

For publication, start a local branch and its remote at the same valid commit. Apply each case independently.

| Change | Expected result |
| --- | --- |
| Stage a link to a missing guide. Create the guide locally and retry without staging it. | Both commit attempts fail. |
| From a clean checkout, push an existing commit with the broken link. | The push fails. |
| Rename a linked heading and restore only the working file. Try committing the staged rename and separately pushing a commit containing it. | Both operations report the stale fragment and fail. |
| Add a broken link in an untracked root Markdown file or make the verifier unavailable. | Commit and push both fail even with a valid candidate. |
| Push a branch deletion with a broken working link, then repair the link and retry. | The first push preserves the branch. The second deletes it. |
| Stage the guide together with the link and run both operations. | The remote receives the repaired tree. |

For every blocked operation, the local and remote branch tips and the staged tree stay unchanged.
