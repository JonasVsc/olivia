# CMake guide

Use CMake to describe how Olivia's C23 libraries, executables, and tests
build. Give each target the settings it needs and expose only the
requirements its consumers share.

## Define targets and dependencies

- Put `cmake_minimum_required()` before `project()`. Select the minimum
  version from the features the build uses and verify it on the supported
  toolchains. Enable C with `project(Olivia LANGUAGES C)`.
- Use lowercase commands, four spaces per indentation level, and
  `snake_case` target names. List source files explicitly in
  `add_library()`, `add_executable()`, or `target_sources()`.
- Use `target_compile_features()` with [`c_std_23`](https://cmake.org/cmake/help/latest/prop_gbl/CMAKE_C_KNOWN_FEATURES.html)
  to request at least C23 mode. Set `C_EXTENSIONS` to `OFF` on each Olivia
  target that compiles C. Compile the actual code to check support for
  individual features such as `nullptr`.
- Link dependencies by target with `target_link_libraries()`. Prefer the
  imported targets a package provides through `find_package()`. Keep
  machine-specific library and include paths out of project files.

Choose the scope of each include directory, compile feature, definition,
or dependency based on who needs it.

| Scope | Used to build the target | Passed to consumers | Example |
| --- | --- | --- | --- |
| `PRIVATE` | Yes | No | Warnings for one library |
| `PUBLIC` | Yes | Yes | C23 for a library whose public header uses `bool` |
| `INTERFACE` | No | Yes | Include directory of a header-only library |

For static libraries, a private link dependency can still appear on the
final executable's link line. Keep its compile settings private unless
the public headers need them.

## Choose build settings

- Keep generated files in a dedicated build directory for each generator
  and toolchain. Reuse project presets when available.
  Share portable settings in [`CMakePresets.json`](https://cmake.org/cmake/help/latest/manual/cmake-presets.7.html#introduction)
  and keep `CMakeUserPresets.json` local.
- For a single-configuration generator such as Ninja, set `CMAKE_BUILD_TYPE`
  at configure time. For a multi-configuration generator such as Visual
  Studio, select the same configuration with `--config Debug` when building
  and `-C Debug` when running CTest.
- Apply warnings with `target_compile_options()` and `PRIVATE` scope. For
  GCC and Clang with a GNU-style command line, start with `-Wall -Wextra`.
  Avoid global edits to `CMAKE_C_FLAGS`.
- Use `Debug` for iteration and `RelWithDebInfo` for profiling. Check the
  actual compiler options before comparing results. For GCC and Clang,
  `-O0 -g` and `-O2 -g` are useful starting points respectively. Evaluate
  more aggressive optimizations separately and preserve compatibility
  with the minimum supported processor.

## Register tests

Include [`CTest`](https://cmake.org/cmake/help/latest/module/CTest.html)
in the top-level `CMakeLists.txt`. Guard test targets and registrations
with `if(BUILD_TESTING)` so a build with `BUILD_TESTING=OFF` can skip test
dependencies. Pass the executable target name to `add_test()` so CMake
can locate the binary for the selected configuration.

## Check incremental builds

Let the compiler track header dependencies. For generated files, use
[`add_custom_command(OUTPUT ...)`](https://cmake.org/cmake/help/latest/command/add_custom_command.html)
with explicit inputs in `DEPENDS`. List secondary outputs in `BYPRODUCTS`,
connect the outputs to their consuming targets, and preserve timestamps
when generated content stays the same.

Compare these cases with the same toolchain, job count, and comparable
cache conditions. Count recompiled files and include link time.

| Change | Expected work |
| --- | --- |
| Fresh build directory | Build the requested targets and their dependencies. |
| No changes | Skip compilation and linking. |
| Private `.c` edit | Recompile that file and update affected libraries and executables. |
| Shared header edit | Recompile files that include the header directly or indirectly and update dependent targets. |

## Build and test the motion example

This standalone exercise uses the [C23 motion example](../coding/c23-style.md#example-of-a-borrowed-view).
Use a new scratch directory with CMake 3.22 or later, Ninja, and a working
C23 Clang toolchain on your path. These choices apply to the exercise.

1. Create an `include/` directory in the scratch directory. Save the two C
   blocks from the coding guide as `include/motion.h` and `motion.c`.
2. Save this test as `test_motion.c`. It checks that a partial update leaves
   the second position unchanged.

   ```c
   #include "motion.h"

   int main(void) {
       float positions[] = {1.0f, 4.0f};
       const float velocities[] = {2.0f, -4.0f};
       motion_view view = {positions, velocities, 2};

       if (!motion_step(view, 1, 0.5f)) {
           return 1;
       }
       return positions[0] == 2.0f && positions[1] == 4.0f ? 0 : 1;
   }
   ```

3. Save this file as `CMakeLists.txt` alongside `motion.c`. The test gets
   the include path and C23 requirement by linking to `olivia_motion`.

   ```cmake
   cmake_minimum_required(VERSION 3.22)
   project(motion_example LANGUAGES C)

   add_library(olivia_motion STATIC motion.c)
   target_include_directories(olivia_motion PUBLIC include)
   target_compile_features(olivia_motion PUBLIC c_std_23)
   set_target_properties(olivia_motion PROPERTIES C_EXTENSIONS OFF)

   include(CTest)
   if(BUILD_TESTING)
       add_executable(test_motion test_motion.c)
       target_link_libraries(test_motion PRIVATE olivia_motion)
       set_target_properties(test_motion PROPERTIES C_EXTENSIONS OFF)
       add_test(NAME motion_partial_batch COMMAND test_motion)
   endif()
   ```

4. Run these commands from the scratch directory in PowerShell.

   ```powershell
   cmake -S . -B build/debug -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
   cmake --build build/debug --parallel
   ctest --test-dir build/debug --output-on-failure --no-tests=error
   ```

5. Confirm that CTest runs `motion_partial_batch` and reports one passing
   test. Repeat the build command without edits and check that Ninja skips
   compilation and linking.
