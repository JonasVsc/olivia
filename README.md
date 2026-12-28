# Olivia

Olivia currently includes guides for writing documentation, reviewing
specifications, and preparing commits. Start with the
[agent guide](AGENTS.md) to find the instructions for your task. If you
plan to edit a tutorial and commit the change, use both indexes below.

## Find a guide

| Task | Start here | Reference |
| --- | --- | --- |
| Write or review documentation and specifications | [Documentation index](context/documentation/index.md) | [Documentation standard](context/documentation/documentation-standard.md) and [normative language](context/documentation/normative-language.md) |
| Create a commit or review a commit message | [Commit index](context/commits/index.md) | [Conventional Commits](context/commits/conventional-commits.md) |

## Add a documentation guide

The documentation index tells agents to read every other Markdown file
directly in `context/documentation/`. You can add a guide without editing
the index or `AGENTS.md`.

1. Create a `.md` file directly in `context/documentation/`. For example,
   use `code-examples.md` for guidance on writing code examples.
2. Explain when the guide applies. Include an example that shows readers
   how to follow the guidance.
3. Run this PowerShell command from the repository root to list the guides
   an agent will read for a documentation task.

   ```powershell
   Get-ChildItem -LiteralPath context/documentation -File -Filter '*.md' |
       Where-Object Name -ne 'index.md' |
       Select-Object -ExpandProperty Name
   ```

4. Check that your file appears exactly once alongside
   `documentation-standard.md` and `normative-language.md`. If it's missing,
   check the file extension and make sure the file isn't in a subdirectory.
