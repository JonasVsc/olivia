# Technology stack for olivia verify (Informative)

Use **C23 with Clang**, **CMake and Ninja** for incremental builds, **CTest** for tests, **cmark 0.31.2** for Markdown and **ICU** for Unicode heading text in the [documentation verifier](../specs/documentation-verification.md). This decision applies to `olivia verify` only.

## Language standard

Require C23 without compiler extensions or fallback to an older standard. Apply these [CMake target properties](https://cmake.org/cmake/help/latest/prop_tgt/C_STANDARD.html) to `olivia` and its C test targets. Leave cmark’s own language settings intact.

```cmake
set_target_properties(olivia PROPERTIES
    C_STANDARD 23
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
)
```

Use `constexpr` for typed compile-time constants, `static_assert` for invariants, and `nullptr` for null pointers. Mark functions whose results need checking with `[[nodiscard]]` so ignoring a result fails the build under `-Werror`.

## Build performance

We prioritized time from a source edit to a test result. On this Windows x64 machine, the C17 prototype took a median **289 ms** across seven incremental builds and test runs. C++20 with `std::filesystem` took 1,179 ms. Both used Clang 22.1.3 and cmark. The earlier Rust prototype took 524 ms with Cargo and pulldown-cmark.

The prototypes counted links and headings in nine documents. These figures predate the switch to C23 and exclude initial setup, formatting, and static analysis. Remeasure with the actual verifier as it grows. C also leaves memory ownership and platform-specific path handling to us. Test UTF-8 paths, cleanup on errors, and repository boundaries explicitly.

## Parser behavior

Link [cmark 0.31.2](https://github.com/commonmark/cmark/releases/tag/0.31.2) statically. Pin the [source archive](https://codeload.github.com/commonmark/cmark/tar.gz/refs/tags/0.31.2) in CMake with SHA-256 `f9bc5ca38bcb0b727f0056100fac4d743e768872e3bacec7746de28f5700d697`. Fetch it at setup only. Run the built executable directly for offline, read-only verification.

- Visit link, image, and heading nodes on entry. Use `cmark_node_get_start_line` for one-based diagnostics. Links inside code do not produce link nodes.
- Keep the Markdown source. Check the node’s source span for inline syntax and preserve the original destination for diagnostics. For example, `cmark_node_get_url` decodes `a&amp;b.png` to `a&b.png`.
- Check the heading marker in the source to exclude underlined headings. Collect visible text and inline code with the pinned cmark source’s buffer and UTF-8 helpers. Use ICU’s root locale for lowercasing. Case folding would change `Straße` to `strasse` and break a link to `#straße`.
- Index headings on the first fragment lookup per target during a run. Reading a linked Markdown file outside the input directories supplies its headings without adding its links to the scan. Recognize mixed-case Markdown extensions on resolved targets because `guide.MD` can refer to `guide.md` on Windows.

Use the Windows SDK’s `icu.h` and `icu.lib` on Windows. On other platforms install the ICU development package for CMake’s `ICU::uc` target.

## Windows setup

Use an x64 Visual Studio Developer PowerShell with LLVM, CMake, and Ninja on `PATH`. The bundled LLVM tools are under `$env:VSINSTALLDIR\VC\Tools\Llvm\x64\bin`. cmark’s CMake project detects both C and C++ compilers. Install Git for Windows for the [publication tests and hooks](../workflows/factory-workflow.md#enable-documentation-checks). It provides the shell and `mktemp` used by the hooks.

Configure and build from the repository root with CMake 3.28 or newer. The first configuration downloads cmark. For offline setup with a verified copy of the source, pass `-DFETCHCONTENT_SOURCE_DIR_CMARK=<absolute path to extracted cmark>`.

```powershell
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build
.\build\olivia.exe verify
```

The command checks local paths and Markdown headings. It reports symbolic links and reparse points as errors to avoid following redirects outside the repository. Exit status `0` means verification passed, `1` means verification failed, and `2` indicates incorrect command usage.

## Verification checks

Compile Olivia’s targets with `-Wall -Wextra -Wpedantic -Werror`. Keep these flags local to Olivia. During edits, build incrementally and run focused tests. Before committing C changes, run all tests and both Clang checks. Any failure blocks the commit and push.

```powershell
cmake --build build
ctest --test-dir build --no-tests=error --output-on-failure
clang-format --dry-run --Werror src/main.c src/files.c src/markdown.c src/headings.c src/verify.h
clang-tidy -p build src/main.c src/files.c src/markdown.c src/headings.c
```

Include new Olivia sources and headers in [clang-format](../../.clang-format) and run [clang-tidy](../../.clang-tidy) on the translation units that include them. Skip third-party and generated files. Static analysis took a median 330 ms for one C file in the probe, so keep it outside the frequent edit-and-test cycle.

Use CTest to run the [acceptance cases](../specs/documentation-verification.md#acceptance-cases) in temporary directories and assert exit status and diagnostics. For memory and buffer changes, repeat the tests in a separate AddressSanitizer build. Use `build-asan`, `RelWithDebInfo`, and `'-DCMAKE_C_FLAGS=-fsanitize=address -fno-omit-frame-pointer'` with the Clang runtime directory on `PATH`.
