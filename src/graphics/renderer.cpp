#include "renderer.hpp"

#include "core/types.hpp"

#include "platform/window.hpp"

#include "gpu/device.hpp"
#include "gpu/surface.hpp"
#include "gpu/swapchain.hpp"

#include <scope_guard.hpp>
#include <cstdlib>

namespace olivia::graphics
{
	struct Renderer_T
	{
		gpu::Device device;
		gpu::Swapchain swapchain;
	};

} // namespace olivia::graphics

namespace olivia::graphics::renderer
{
	Result create(gpu::Device device, const RendererCreateInfo& create_info, Renderer* renderer)
	{
		if (!create_info.surface || !create_info.window || !renderer)
			return Error;

		gpu::SwapchainCreateInfo swapchain_ci = {.window = create_info.window, .surface = create_info.surface, .vsync = create_info.vsync};

		auto rndr = static_cast<Renderer>(calloc(1, sizeof(Renderer_T)));
		if (!rndr)
			return Error;

		auto sg_rndr = sg::make_scope_guard([rndr]() noexcept { free(rndr); });
		
		rndr->device = device;

		if (gpu::swapchain::create(device, swapchain_ci, &rndr->swapchain) != Success)
			return Error;

		*renderer = rndr;
		rndr = nullptr;

		destroy(rndr);

		sg_rndr.dismiss();
		return Success;
	}

	void destroy(Renderer renderer)
	{
		if (!renderer)
			return;

		gpu::swapchain::destroy(renderer->swapchain);

		free(renderer);
	}

} // namespace olivia::graphics::renderer