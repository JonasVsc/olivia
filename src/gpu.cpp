#include "gpu.hpp"
#include "types.hpp"
#include "platform.hpp"

#define VOLK_IMPLEMENTATION
#include <volk.h>

#include <scope_guard.hpp>
#include <SDL3/SDL_vulkan.h>

namespace olivia
{
	struct GPU_T
	{
		VkInstance instance{};
	};

} // namespace olivia

namespace olivia::gpu
{
	Result init(GPU* gpu)
	{
		if (!gpu)
			return Error;

		auto g = static_cast<GPU>(calloc(1, sizeof(GPU_T)));

		if (!g)
			return Error;

		auto sg_alloc = sg::make_scope_guard([g]() noexcept { free(g); });

		if (volkInitialize() != VK_SUCCESS)
			return Error;

		VkApplicationInfo app_info = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
									  .pApplicationName = "olivia",
									  .pEngineName = "olivia",
									  .engineVersion = VK_MAKE_VERSION(0, 1, 0),
									  .apiVersion = VK_API_VERSION_1_3};

		Uint32 inst_ext_count = 0;
		auto inst_ext = SDL_Vulkan_GetInstanceExtensions(&inst_ext_count);

		VkInstanceCreateInfo instance_ci = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
											.pApplicationInfo = &app_info,
											.enabledExtensionCount = inst_ext_count,
											.ppEnabledExtensionNames = inst_ext};

#ifdef _DEBUG
		const char* validation_layers[] = {"VK_LAYER_KHRONOS_validation"};

		instance_ci.enabledLayerCount = 1;
		instance_ci.ppEnabledLayerNames = validation_layers;

#endif

		if (vkCreateInstance(&instance_ci, nullptr, &g->instance) != VK_SUCCESS)
			return Error;

		volkLoadInstance(g->instance);

		*gpu = g;

		sg_alloc.dismiss();
		return Success;
	}

	void shutdown(GPU gpu)
	{
		if (!gpu)
			return;

		vkDestroyInstance(gpu->instance, nullptr);
		free(gpu);
	}

	void* get_instance(GPU gpu)
	{
		return gpu->instance;
	}

} // namespace olivia::gpu