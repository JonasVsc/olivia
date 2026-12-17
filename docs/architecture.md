# Olivia agent map

## Where code goes

| Concern | Location |
| --- | --- |
| Game-facing API | `engine/include/olivia.hpp` declares `Application` and the game factory. Public types such as `result.hpp` live under `engine/include/olivia/`. |
| Game implementation | `games/sandbox/src/game.cpp` defines `olivia::create_application()` and supplies callbacks. |
| Entry and lifecycle | `engine/src/main.cpp` passes the factory result to `engine/src/engine/run.cpp`. |
| Private engine modules | Keep headers beside implementations under `engine/src/<module>/`. Only the engine target sees this include root. |

Under `engine/src/`:

- `platform/platform.*` owns the SDL window, events, quit flag, size and minimized state.
- `time/time.*` supplies the nanosecond clock. The loop converts elapsed time to seconds.
- `gpu/init.cpp` handles Vulkan setup, device selection, swapchain recreation, frame resources and teardown.
- `gpu/frame.cpp` handles image acquisition, command recording, submission and presentation.
- `gpu/internal.hpp` shares backend state between GPU files. The loop uses `gpu/init.hpp` and `gpu/frame.hpp`.
- `core/` contains logging, `guard` for early returns and `defer` for scope cleanup.

## Runtime order

1. Validate all four callbacks. Initialize platform, GPU, then game.
2. Poll events. Quit exits the loop. While minimized, wait for an event and reset the time baseline.
3. Update the game, begin the GPU frame, render, then end the frame. Both frame calls handle `SkipFrame` before `guard` because it propagates every non-success result. A skipped begin still follows an update.
4. After successful game initialization, cleanup waits for the GPU, shuts down the game, then destroys GPU and platform resources.

## Build wiring

- Root CMake adds `thirdparty`, `engine`, then `games`. SDL3 and volk are private engine dependencies.
- Register engine translation units in `engine/CMakeLists.txt` for the static `olivia` library.
- Register game sources in the game's own `CMakeLists.txt`. Link `olivia::olivia` and add new game directories in `games/CMakeLists.txt`.
- `CMakePresets.json` defines matching configure and build presets for `{windows,linux}-{debug,release}`.
