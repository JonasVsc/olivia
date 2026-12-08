#include "platform/window.hpp"

#include "gpu/instance.hpp"
#include "gpu/surface.hpp"
#include "gpu/device.hpp"

#include "graphics/renderer.hpp"

#include "core/types.hpp"

#include <scope_guard.hpp>

int main()
{
	olivia::platform::Window window{nullptr};

	auto win_ret = olivia::platform::window::create({.title = "olivia", .width = 800, .height = 600}, &window);
	if (win_ret != olivia::Success)
		return win_ret;
	auto sg_win = sg::make_scope_guard([window]() noexcept { olivia::platform::window::destroy(window); });

	olivia::gpu::Instance instance{nullptr};
	auto inst_ret = olivia::gpu::instance::create(&instance);
	if (inst_ret != olivia::Success)
		return inst_ret;
	auto sg_inst = sg::make_scope_guard([instance]() noexcept { olivia::gpu::instance::destroy(instance); });

	olivia::gpu::Surface surface{nullptr};
	auto surf_ret = olivia::gpu::surface::create(window, instance, &surface);
	if (surf_ret != olivia::Success)
		return surf_ret;
	auto sg_surf = sg::make_scope_guard([surface]() noexcept { olivia::gpu::surface::destroy(surface); });

	olivia::gpu::Device device{nullptr};
	auto dvc_ret = olivia::gpu::device::create(instance, surface, &device);
	if (dvc_ret != olivia::Success)
		return dvc_ret;
	auto sg_dvc = sg::make_scope_guard([device]() noexcept { olivia::gpu::device::destroy(device); });

	olivia::graphics::RendererCreateInfo render_ci = {.window = window, .surface = surface, .vsync = true};

	olivia::graphics::Renderer renderer{nullptr};
	auto rndr_ret = olivia::graphics::renderer::create(device, render_ci, &renderer);
	if (rndr_ret != olivia::Success)
		return rndr_ret;
	auto sg_rndr = sg::make_scope_guard([renderer]() noexcept { olivia::graphics::renderer::destroy(renderer); });

	for (;;)
	{
		olivia::platform::window::poll_events(window);

		if (olivia::platform::window::should_close(window))
			break;
	}

	return 0;
}