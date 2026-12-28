# Build guide index

Use this index before you configure, change, review, or troubleshoot an
Olivia build. This includes CMake targets, dependencies, presets, toolchains,
generated files, and CTest registration.

## Load the guides

1. List the `*.md` files directly in `context/build/` from the repository
   root. Exclude `index.md` and skip subdirectories.
2. Read every file in the list. If the list is empty, continue with the task.
3. Identify the affected targets and their consumers. Check the relevant
   `CMakeLists.txt` files, modules, presets, and continuous integration jobs
   when available. For C source or header changes, also follow the
   [coding index](../coding/index.md).

## Check the build

Configure a fresh build directory, build the affected targets, and run
their tests. Check that CTest actually ran the intended tests. If it found
none, report the gap and check the configuration and test registration.
Repeat the build without edits to check for unnecessary work.
Report the generator, compiler, configuration, and any checks you could
not run. Distinguish a standalone example from a repository build.

## Add a guide

1. Create a `.md` file directly in `context/build/`.
2. State when the guide applies. Use examples to clarify exceptions.
3. Repeat the listing step and confirm that your file appears exactly once.

The next build task will include the guide without changes to this index
or `AGENTS.md`.
