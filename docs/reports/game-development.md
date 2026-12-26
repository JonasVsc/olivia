# Game development and continuous improvement (Informative)

This report covers the [game development cases](../specs/product-development.md#game-development-readiness). The initial factory revision was `ec23e89`. The paired run used the published improvements through `7bbdfcea747beeb3426e85f4e32a183f6a9304cd`. The [earlier CLI and recovery demonstration](factory-readiness.md) is separate.

Codex chose and implemented each task. Fresh read-only agents reviewed the exact verified changes, including plans. The [bounded workflow](../workflows/run.md) used trusted single-writer checkouts, full histories and an operator-authorized upstream per repository. Only factory iterations went to Olivia's `origin/master`. All product destinations were local bare repositories on `main`.

The accompanying `olivia-game-evidence.zip` contains the product histories as Git bundles, `REPORT.md`, the portable file under `play/`, independent observers, captured frames, check logs and literal review lines. It stays outside Olivia. The input specifications are `936143b:SPEC.md` and its operator revision `8ab2872:SPEC.md` in the game bundle, and `78aafa9:SPEC.md` in the Java bundle. The maintenance bundle diverges from the game at `234b1df`. The two fault injections and the specification inputs are operator fixtures.

## Demonstrated environments

All observations were on Windows x64 with Git for Windows 2.56 and CMake 4.5.1. The game used JavaScript and SVG, Node 26.13.1 for testing and Edge 159.0.4402.78 for play and rendering. Its self-contained HTML file required only the browser at runtime. The second product used Microsoft OpenJDK 17.0.21.1 to build and run an executable JAR. Olivia used the [verifier build environment](../decisions/verification-stack.md#windows-setup), Clang 22.1.3 and offline cmark 0.31.2.

## Observations

| Case | Evidence |
| --- | --- |
| Start and deliver | A fresh agent began with only the committed specification, no template or backlog and six available iterations. It chose rules at `693a252`, reassessed and delivered the portable package at `234b1df` without another operator prompt. Two clean builds matched. A local build with an unstaged source asset succeeded while isolated verification named the missing asset. Including it restored the verified tree. |
| Play and inspect | An independent observer launched the copied file offline outside the checkout, used browser key events and captured 17 rendered frames at 1280 by 800. Pixel checks and visual inspection confirmed the initial scene, controls, movement, blocked moves, progress, both endings, frozen play and restart. The observer read no application state. |
| Maintain | At `baf29c5` a collision fault failed a route test and packaged browser test. At `bcb24e5` an incorrect color passed the original tests but failed the external pixel check. A new packaged screenshot assertion reproduced it. Both repairs passed fresh verification and restored a byte-identical package. The original specification stayed unchanged. |
| Change environments | On the Java product, removing the JDK bin directory from PATH blocked verification at `javac`. Both tips and the staged tree stayed fixed. Restoring it verified the same tree. A clean clone passed the documented commands and four independent process observations outside the checkout. |
| Improve while building | Two native suites passed with a documentation target present only in working files. The old candidate command issued a receipt for game tree `224bbe2` despite a missing target in its archive. The later hooks remained active. The [regression](../../tests/iteration.cmake) failed before `4d631b0`. After publication the original game and Java snapshots failed by target, their repairs passed and the pending product tree `edc564a` failed on the expected missing link. |
| Stop and recover | The initial product-only run recorded the limitation, verified exported documents separately and completed with Olivia unchanged. In the authorized follow-up the product assessment reported zero of three iterations after one factory publication. The [paired regression](../../tests/run.cmake) reproduced missing peer accounting. Revision `7bbdfce` checked both upstreams and summed the histories. A fresh session read the private stop note, confirmed the staged tree and three preserved file hashes, and saw two of three iterations used. |
| Evolve | The operator added a control at `8ab2872`. The old tests passed, but independent inputs and new model and browser checks failed. The resumed agent added the behavior, documentation and tests together. The [isolated check](../../tools/checkout.cmake) verified the complete documents before the product checks. A new independent review covered only that product pair. |
| Finish | The game at `6fb248f` passed seven tests in a fresh checkout. Two offline runs each passed 23 frame checks including the original routes, pause, blocked movement while paused, resume and restart. Both assessments reported three of three iterations. Repeating with the same inputs left the game at `6fb248f` and Olivia at `7bbdfce`. The unrelated file retained its digest. |

The clean factory build passed all ten CTest scenarios and both Clang checks. Its paired Java assessment counted one product and two factory commits. The approval audit found no duplicate or unreviewed delivery. One earlier candidate screenshot showed a tiled scene and failed the pixel check. The published package matched the candidate byte for byte. Neither published run reproduced the tiling. The archive retains the failed capture. Some Windows console logs garbled non-ASCII characters. The committed UTF-8 inputs and rendered feedback were inspected separately.

All required cases passed in the environments above. The agent still enforces permissions and the limit, interprets evidence and obtains independent reviews. CMake checks Git objects and destinations but cannot authenticate a reviewer. This report is a separate documentation iteration after the completed run.

## Independent approvals

Each row names the published commit, its sole parent and the exact verified tree. All these reviews returned APPROVED. The evidence archive includes full IDs and logged verdicts. Its audit checks every product commit against the approvals and explicit operator inputs.

| History | Commit | Parent | Tree |
| --- | --- | --- | --- |
| Game | `693a252` | `936143b` | `e10207a` |
| Game | `234b1df` | `693a252` | `55f3442` |
| Maintenance | `ee32403` | `baf29c5` | `5d86017` |
| Maintenance | `12a69b7` | `bcb24e5` | `2051db1` |
| Java | `9aaaf81` | `78aafa9` | `36a3d7c` |
| Olivia | `4d631b0` | `ec23e89` | `dd53344` |
| Olivia | `7bbdfce` | `4d631b0` | `605aeab` |
| Game | `6fb248f` | `8ab2872` | `5d8a8f8` |

## Reproduction

Run these commands from a new extraction in PowerShell 7 on Windows. Set `$factory` to the absolute path of a clone containing the recorded factory history. The archive's report includes the original and revised inputs, commands for the fault revisions, individual observations, screenshots and environment details.

```powershell
git clone --bare coast.bundle coast.git
git clone --bare repairs.bundle repairs.git
git clone --bare span.bundle span.git
./audit.ps1 -Factory $factory
git clone coast.git game
git clone span.git lines
cmake -E chdir game cmake -P tools/build.cmake
cmake -E chdir game cmake -P tools/check.cmake
Copy-Item game/build/Tidepost.html .
node observe.mjs Tidepost.html replay-frames pause
./inspect.ps1 -Frames replay-frames -Left 337 -Top 214 -PitchX 121 -PitchY 121 -Pause
cmake -E chdir lines cmake -P tools/check.cmake
Copy-Item lines/build/span.jar .
node span-observe.mjs
```

To repeat live development, create separate local bare remotes at the specification inputs. Follow the [run procedure](../workflows/run.md#agent-procedure) with fresh implementing and review sessions. Withhold factory writes for initial delivery. Introduce each fault only in a disposable maintenance fork and use the revised input for evolution. For the [paired run](../workflows/run.md#work-across-repositories), use a disposable factory clone and preserve both original starts through the interruption. When reproducing the baseline limitation, count both histories manually until the paired command is available. Exercise the actual observation on the baseline and verify it again after publication. New changes require new independent verdicts.
