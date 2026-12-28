# Olivia

Olivia targets C23 with CMake. You can [build and test the motion example](context/build/cmake.md#build-and-test-the-motion-example)
in a scratch directory to check your toolchain.

## Find a guide

Start with the [agent guide](AGENTS.md) to find the instructions for your
task. If you write a C test and register it with CTest, follow both the
coding and build indexes.

| Task | Start here | Reference |
| --- | --- | --- |
| Write, review, or optimize C code and tests | [Coding index](context/coding/index.md) | [C23 coding style](context/coding/c23-style.md) |
| Configure, change, or troubleshoot the build | [Build index](context/build/index.md) | [CMake guide](context/build/cmake.md) |
| Review a code, test, or build change | [Review index](context/review/index.md) | [Independent review](context/review/independent-review.md) |
| Write or review documentation and specifications | [Documentation index](context/documentation/index.md) | [Documentation standard](context/documentation/documentation-standard.md) and [normative language](context/documentation/normative-language.md) |
| Create a commit or review a commit message | [Commit index](context/commits/index.md) | [Conventional Commits](context/commits/conventional-commits.md) |

The author writes and runs focused tests. For [higher-risk changes](AGENTS.md#verify-the-result),
a second agent reviews the patch and runs checks independently. The
reviewer gets the requirements and the patch without the author's chat
history.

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
