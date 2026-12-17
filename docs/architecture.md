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
- `gpu/vma.cpp` compiles VMA once. GPU init imports functions from volk. `g_context.allocator` lives with the device across swapchain recreation. Swapchain images remain Vulkan-owned.
- `graphics/init.*` is reserved for graphics resources. The engine owns GPU lifetime and calls `graphics/render.*` for each frame.
- `gpu/frame.cpp` handles acquisition, Vulkan 1.3 dynamic rendering, submission and presentation. GPU files share state via `gpu/internal.hpp`.
- `core/` contains logging, `guard` for early returns and `defer` for scope cleanup.

## Runtime order

1. Validate init, update and shutdown. Initialize platform, GPU, graphics, then game.
2. Poll events. Quit exits the loop. While minimized, wait for an event and reset the time baseline.
3. Update the game, then call `graphics::render()`. It begins the frame, clears to black and ends the frame. It consumes `SkipFrame` at either boundary and propagates errors.
4. After successful game initialization, the engine waits for the GPU, shuts down the game, then destroys graphics, GPU and platform resources in that order.

## Build wiring

- Root CMake adds `thirdparty`, `engine`, then `games`. SDL3, volk and VMA are private engine dependencies. Use `git submodule update --init --recursive` to populate them.
- Register engine translation units in `engine/CMakeLists.txt` for the static `olivia` library.
- Register game sources in the game's own `CMakeLists.txt`. Link `olivia::olivia` and add new game directories in `games/CMakeLists.txt`.
- `CMakePresets.json` defines matching configure and build presets for `{windows,linux}-{debug,release}`.
