#include "instance.hpp"
#include "core/types.hpp"

#define VOLK_IMPLEMENTATION
#include <volk.h>

#include <scope_guard.hpp>
#include <SDL3/SDL_vulkan.h>

namespace olivia::gpu
{
	struct Instance_T
	{
		VkInstance handle{};
	};

} // namespace olivia::gpu

namespace olivia::gpu::instance
{
	Result create(Instance* instance)
	{
		if (!instance)
			return Error;

		auto inst = static_cast<Instance>(calloc(1, sizeof(Instance_T)));

		if (!inst)
			return Error;

		auto sg_alloc = sg::make_scope_guard([inst]() noexcept { free(inst); });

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

		if (vkCreateInstance(&instance_ci, nullptr, &inst->handle) != VK_SUCCESS)
			return Error;

		volkLoadInstance(inst->handle);

		*instance = inst;

		sg_alloc.dismiss();
		return Success;
	}

	void destroy(Instance instance)
	{
		if (!instance)
			return;

		vkDestroyInstance(instance->handle, nullptr);
		free(instance);
	}

	void* get_handle(Instance instance)
	{
		return instance->handle;
	}

} // namespace olivia::instance