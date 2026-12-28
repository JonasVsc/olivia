# Olivia C23 specification

This page describes the behavior of Olivia at the revision you are
reading. See the [project overview](README.md) for build instructions
and the [task log](tasks/README.md) for earlier changes and their evidence.

## Executable

Run `olivia` without arguments. It requires no standard input. On success,
it writes exactly one line to standard output and exits successfully.
The line contains the following text followed by a newline.

```text
Olivia
```

The [entry point](../src/main.c) determines the exit status from the
result of the output operation.

| Condition | Exit status |
| --- | --- |
| `puts` reports success | `EXIT_SUCCESS` |
| `puts` returns `EOF` | `EXIT_FAILURE` |

The program does not check for errors that occur only when the runtime
flushes buffered output at shutdown.

## Build and test configuration

The [CMake project](../CMakeLists.txt) builds the `olivia` executable from
`src/main.c`. The target requests C23 through `c_std_23` and sets
`C_EXTENSIONS` to `OFF`.

| CMake setting | Executable | CTest registration |
| --- | --- | --- |
| `BUILD_TESTING=ON` (default) | `olivia` | `olivia_startup` runs the executable without arguments. |
| `BUILD_TESTING=OFF` | `olivia` | No tests registered. |

## Verification

Follow the [Windows build and test steps](README.md#build-and-test-on-windows).
Check the output line when you run the executable directly. A passing
`olivia_startup` confirms successful exit only. It does not compare the
text or exercise the output failure path.
