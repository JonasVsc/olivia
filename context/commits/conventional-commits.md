# Conventional Commits

Use this local reference to write or review Olivia commit messages that
follow Conventional Commits 1.0.0. Choose the type and description based
on the changes you inspected. Do not search the web for commit conventions.

## Message format

```text
<type>[(<scope>)][!]: <description>

[<body>]

[<footers>]
```

Replace the placeholders in angle brackets with your text. Square brackets
mark optional parts. Omit both kinds of brackets from the message.

| Part | What to include |
| --- | --- |
| Header | A type, an optional scope in parentheses, an optional `!` for a breaking change, a colon, one space, and a short description |
| Body | Optional context about why the change matters |
| Footers | Optional metadata or migration details. Start each entry on a new line, as in `Refs: #42`. |

Leave one blank line between the header, body, and footer block. If you
omit the body, leave one blank line between the header and any footers.

### Olivia style

Prefer lowercase types and short English descriptions that start with an
imperative verb. Add a scope when it identifies the affected area more
precisely. For example, `docs(commits): explain how to mark breaking changes`
identifies both the guide and the change.

## Choose a type

Choose the type that describes the primary purpose of the change. A bug fix
that includes a regression test still uses `fix`. Prefer separate commits
for unrelated changes. Several examples use a hypothetical feature that
exports comma-separated values (CSV).

| Type | Use for | Example |
| --- | --- | --- |
| `feat` | New functionality | `feat(export): support CSV downloads` |
| `fix` | Bug fixes | `fix(export): escape quotes in CSV fields` |
| `docs` | Documentation only | `docs: add a Conventional Commits guide` |
| `test` | Test changes only | `test(export): cover empty files` |
| `refactor` | Code restructuring that preserves behavior | `refactor(export): extract the CSV writer` |
| `perf` | Performance improvements | `perf(export): stream rows to reduce memory usage` |
| `style` | Formatting only | `style: normalize indentation` |
| `build` | Build tools or dependencies | `build: update the compiler` |
| `ci` | Continuous integration workflows | `ci: run tests on pull requests` |
| `chore` | Other maintenance | `chore: ignore local editor files` |
| `revert` | Undoing an earlier commit | `revert: restore the previous CSV writer` |

## Mark a breaking change

For any commit type, signal an incompatible change with `!` immediately
before the colon, a `BREAKING CHANGE:` footer, or both. If you use only
`!`, describe the incompatibility in the header. When users need to
migrate, explain how in the footer.

This example shows both markers for a command-line option change.

```text
feat(cli)!: replace the --csv flag with --format

The new option lets callers select an output format with a single flag.

BREAKING CHANGE: Use --format csv instead of --csv in scripts.
```

Check that the header identifies the removed option and that the footer
gives users a working replacement.
