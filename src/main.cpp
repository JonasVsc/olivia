#include "platform.hpp"
#include "gpu.hpp"
#include "surface.hpp"
#include "types.hpp"

#include <scope_guard.hpp>

int main()
{
	olivia::Platform platform{nullptr};

	auto plat_ret = olivia::platform::init(&platform);
	if (plat_ret != olivia::Success)
		return plat_ret;

	auto sg_plat = sg::make_scope_guard([platform]() noexcept { olivia::platform::quit(platform); });

	olivia::Window window{nullptr};

	auto win_ret = olivia::platform::create_window(platform, {.title = "olivia", .width = 800, .height = 600}, &window);

	if (win_ret != olivia::Success)
		return win_ret;

	auto sg_win = sg::make_scope_guard([platform, window]() noexcept { olivia::platform::destroy_window(platform, window); });

	olivia::GPU gpu{nullptr};

	auto gpu_ret = olivia::gpu::init(&gpu);

	if (gpu_ret != olivia::Success)
		return gpu_ret;

	auto sg_gpu = sg::make_scope_guard([gpu]() noexcept { olivia::gpu::shutdown(gpu); });

	olivia::Surface surface{nullptr};

	auto surf_ret = olivia::surface::create(window, gpu, &surface);

	if (surf_ret != olivia::Success)
		return surf_ret;

	auto sg_surf = sg::make_scope_guard([surface]() noexcept { olivia::surface::destroy(surface); });

	for (;;)
	{
		olivia::platform::poll_events(platform);

		if (olivia::platform::window_should_close(window))
			break;
	}

	return 0;
}