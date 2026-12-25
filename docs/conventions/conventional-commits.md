# Conventional Commits

Olivia follows [Conventional Commits 1.0.0](https://www.conventionalcommits.org/en/v1.0.0/). Use this guide when writing or suggesting a commit message.

## Write the header

Start with a type, an optional scope in parentheses, a colon and a space, then a short description. For Olivia, prefer lowercase types and scopes. Name the area affected when it helps the reader.

```text
docs: adopt Conventional Commits
feat(factory): resume an interrupted iteration
fix(verification): report failed checks in the handoff
```

Choose the type by the purpose of the change. Keep tests and documentation that support a feature or fix with that change. Split unrelated work when practical.

| Change | Type | Semantic version impact |
| --- | --- | --- |
| New feature | `feat` | Minor |
| Bug fix | `fix` | Patch |
| Documentation, tests, or internal restructuring | `docs`, `test`, `refactor` | None implied |
| Build, continuous integration, or maintenance | `build`, `ci`, `chore` | None implied |

## Flag breaking changes

A breaking change takes precedence over the table and signals a major release for any type. Put `!` immediately before the colon, add a `BREAKING CHANGE: <description>` footer, or use both. If using only `!`, describe the incompatibility in the header.

## Add context when useful

The optional body explains why the change matters. Separate the header, body, and footer block with a blank line, skipping sections you do not need.

Write footers as `Token: value` or `Token #123`. Use hyphens in multiword names such as `Reviewed-by`. The uppercase `BREAKING CHANGE` is an exception. The equivalent `BREAKING-CHANGE` is also valid.

For example, a future CLI change could include migration instructions.

```text
feat(cli)!: replace the --spec flag with a positional path

Accept the specification path as the first argument so the command
matches the other file-based commands.

BREAKING CHANGE: Replace olivia --spec app.md with olivia app.md.
Refs: #42
```
