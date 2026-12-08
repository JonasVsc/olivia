#include "surface.hpp"
#include "instance.hpp"
#include "platform/window.hpp"
#include "core/types.hpp"

#include <SDL3/SDL_vulkan.h>
#include <scope_guard.hpp>

namespace olivia::gpu
{
	struct Surface_T
	{
		VkInstance instance;
		VkSurfaceKHR handle;
	};

} // namespace olivia::gpu

namespace olivia::gpu::surface
{
	Result create(platform::Window window, Instance instance, Surface* surface)
	{
		if (!surface)
			return Error;

		Surface surf = static_cast<Surface>(calloc(1, sizeof(Surface_T)));

		if (!surf)
			return Error;

		auto sg_surf = sg::make_scope_guard([surf]() noexcept { free(surf); });

		auto win_handle = static_cast<SDL_Window*>(platform::window::get_handle(window));
		auto inst_handle = static_cast<VkInstance>(instance::get_handle(instance));

		if (!SDL_Vulkan_CreateSurface(win_handle, inst_handle, nullptr, &surf->handle))
			return Error;

		surf->instance = inst_handle;

		*surface = surf;

		sg_surf.dismiss();
		return Success;
	}

	void destroy(Surface surface)
	{
		if (!surface)
			return;

		SDL_Vulkan_DestroySurface(surface->instance, surface->handle, nullptr);

		free(surface);
	}

	void* get_handle(Surface surface)
	{
		return surface->handle;
	}

} // namespace olivia::gpu::surface