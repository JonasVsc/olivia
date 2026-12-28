# Olivia

Olivia targets C23 with CMake. Read the [project documentation](docs/README.md)
for the current state of the software. Use the [C23 task log](docs/tasks/README.md)
to trace completed changes to their evidence and documentation.

## Find a guide

Start with the [agent guide](AGENTS.md) to find the instructions for your
task. The guides in `context/` describe how to work on Olivia. You can
[build and test the motion example](context/build/cmake.md#build-and-test-the-motion-example)
in a scratch directory to check your toolchain.

| Task | Start here | Reference |
| --- | --- | --- |
| Create, revise, or review a work plan | [Planning index](context/planning/index.md) | [Plan a change](context/planning/work-plan.md) |
| Write, review, or optimize C code and tests | [Coding index](context/coding/index.md) | [C23 coding style](context/coding/c23-style.md) |
| Design, run, debug, or review tests | [Testing index](context/testing/index.md) | [Design and run focused tests](context/testing/test-cases.md) |
| Run a benchmark or verify a performance change | [Benchmark index](context/benchmark/index.md) | [Compare performance](context/benchmark/measurement.md) |
| Configure, change, or troubleshoot the build | [Build index](context/build/index.md) | [CMake guide](context/build/cmake.md) |
| Review a code, test, or build change | [Review index](context/review/index.md) | [Independent review](context/review/independent-review.md) |
| Record a completed C23 task | [Task recording guide](context/documentation/project-tasks.md) | [C23 task log](docs/tasks/README.md) |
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

4. Check that your file appears exactly once and that `index.md` is absent.
   If your file is missing, check the extension and make sure the file
   isn't in a subdirectory.
