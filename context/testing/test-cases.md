# Design and run focused tests

Use this guide to turn a behavior contract or bug report into a test that
can detect a specific failure.

## Choose cases from the contract

1. Identify the smallest public operation that exposes the behavior. Use
   an integration test when the failure depends on several components.
2. Write down the initial state, input, expected result, and observable
   side effects. Derive the expected values from the contract before
   reading the implementation.
3. Cover a typical success, relevant boundaries, and defined failure
   paths. Check what stays unchanged as well as what changes. Avoid calls
   that violate a precondition unless the contract defines their behavior.

For example, the standalone [motion example](../coding/c23-style.md#expected-results)
starts with two positions and a capacity of two. Reset the positions to
`{1, 4}` before each call and use the example's velocities and time step.

| Count | Expected return | Final positions | Defect the case can expose |
| --- | --- | --- | --- |
| `1` | `true` | `{2, 4}` | Updating the entire buffer for a partial batch |
| `2` | `true` | `{2, 2}` | Rejecting a batch that exactly fits |
| `3` | `false` | `{1, 4}` | Writing positions before rejecting an oversized batch |

## Make failures reproducible

- Give each test a name that identifies the scenario. Set up its own
  state so it can run alone or in any order. Record the seed for randomized
  inputs and preserve the smallest failing input you can reproduce.
- Keep checks active when `NDEBUG` is defined. In a standalone C test,
  print the case name and expected and actual values on failure, then
  return a nonzero exit status.
- For a regression, run the new case before the fix when possible. Confirm
  that it fails for the reported reason. After the fix, rerun the same
  case and the affected tests. Report if you could only test the fixed
  version.

## Verify what ran

After you [build the Debug executable on Windows](../../docs/README.md#build-and-test-on-windows)
with `BUILD_TESTING=ON`, run this command in PowerShell from the repository
root to select the simulation test.

```powershell
ctest --test-dir build/vs -C Debug -R '^olivia_game$' --output-on-failure --no-tests=error
```

Check that CTest reports one passing test named `olivia_game`. The
[simulation test](../../examples/minimal_game/test_game.c) checks timing, movement and bounds.
To verify graphics and keyboard input, run the game separately and move
the triangle with the arrow keys.

If no tests match, check the build directory, configuration, name filter,
and [test registration](../build/cmake.md#register-tests). Report the
command, configuration, test names or counts, and any checks you skipped.
