# Olivia C23 project

The [`olivia` executable](../src/main.c) prints `Olivia` and exits.
The [CMake project](../CMakeLists.txt) requests C23 with compiler extensions
disabled and registers a startup test by default.

## Build and test on Windows

Use CMake with support for your compiler's C23 mode. These commands assume
CMake 4.5 and Visual Studio 2026 with the C++ desktop tools installed.
Run them in PowerShell from the repository root.

1. Configure and build the Debug executable.

   ```powershell
   cmake -S . -B build/vs
   cmake --build build/vs --config Debug
   ```

2. Run the executable and check that it prints `Olivia`.

   ```powershell
   .\build\vs\Debug\olivia.exe
   ```

3. Run the startup test.

   ```powershell
   ctest --test-dir build/vs -C Debug --output-on-failure --no-tests=error
   ```

   CTest runs `olivia_startup` and reports one passing test if the
   executable exits successfully. To skip test registration in a separate
   build, configure it with `-DBUILD_TESTING=OFF`.

## Technical decisions

| Area | Decision |
| --- | --- |
| Language | Use C23 for the implementation and tests. |
| Build | Define targets and their dependencies with CMake. |
| Testing | Register project tests with CTest. |

## Benchmarks

See the [benchmark reports](benchmarks/README.md) for performance
comparisons, reproduction steps, and a template for new measurements.

## Completed work

Open the [C23 task log](tasks/README.md) to find a completed change by
number. Each record describes the outcome and verification results at
the time of delivery and links to the affected files and documentation.
