#include "surface.hpp"
#include "platform.hpp"
#include "gpu.hpp"
#include "types.hpp"

#include <SDL3/SDL_vulkan.h>
#include <scope_guard.hpp>

namespace olivia
{
	struct Surface_T
	{
		VkInstance instance;
		VkSurfaceKHR handle;
	};

} // namespace olivia

namespace olivia::surface
{
	Result create(Window window, GPU gpu, Surface* surface)
	{
		if (!surface)
			return Error;

		Surface surf = static_cast<Surface>(calloc(1, sizeof(Surface_T)));

		if (!surf)
			return Error;

		auto sg_surf = sg::make_scope_guard([surf]() noexcept { free(surf); });

		auto win_handle = static_cast<SDL_Window*>(platform::window_get_handle(window));
		auto gpu_inst = static_cast<VkInstance>(gpu::get_instance(gpu));

		if (!SDL_Vulkan_CreateSurface(win_handle, gpu_inst, nullptr, &surf->handle))
			return Error;

		surf->instance = gpu_inst;

		*surface = surf;

		sg_surf.dismiss();
		return Success;
	}

	void destroy(Surface surface)
	{
		if (!surface)
			return;

		SDL_Vulkan_DestroySurface(surface->instance, surface->handle, nullptr);
	}

} // namespace olivia::surface