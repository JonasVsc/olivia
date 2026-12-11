#include "init.hpp"
#include "context.hpp"

#include "platform/accessors.hpp"
#include "core/guard.hpp"
#include "core/log.hpp"

#define VOLK_IMPLEMENTATION
#include <volk.h>

#include <SDL3/SDL_vulkan.h>
#include <scope_guard.hpp>

namespace olivia::gpu
{
	Context g_context{};

	namespace
	{
		Result create_instance()
		{
			VkApplicationInfo app_info = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
										  .pApplicationName = "olivia",
										  .pEngineName = "olivia",
										  .engineVersion = VK_MAKE_VERSION(0, 1, 0),
										  .apiVersion = VK_API_VERSION_1_3};

			uint32_t inst_ext_count = 0;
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

			if (vkCreateInstance(&instance_ci, nullptr, &g_context.instance) != VK_SUCCESS)
				return Error;

			return Success;
		}

		uint32_t score_physical_device(VkPhysicalDevice physical_device)
		{
			VkPhysicalDeviceProperties properties;
			vkGetPhysicalDeviceProperties(physical_device, &properties);

			// hard requirements

			if (properties.apiVersion < VK_API_VERSION_1_3)
				return 0;

			// soft preferences

			uint32_t score = 0;

			switch (properties.deviceType)
			{
			case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
				score += 50000;
				break;
			case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
				score += 100000;
				break;
			default:
				score += 10000;
			}

			score += properties.limits.maxImageDimension2D;

			return score;
		}

		Result required_family_properties(VkSurfaceKHR surface, VkPhysicalDevice physical_device)
		{
			uint32_t qfp_count = 0;
			vkGetPhysicalDeviceQueueFamilyProperties(physical_device, &qfp_count, nullptr);

			auto qfp_array = static_cast<VkQueueFamilyProperties*>(calloc(qfp_count, sizeof(VkQueueFamilyProperties)));
			if (!qfp_array)
				return Error;

			auto sg_qfp = sg::make_scope_guard([qfp_array]() noexcept { free(qfp_array); });
			vkGetPhysicalDeviceQueueFamilyProperties(physical_device, &qfp_count, qfp_array);

			bool found = false;
			QueueFamilyIndices qf_idx{};

			for (uint32_t i = 0; i < qfp_count; i++)
			{
				auto qfp = qfp_array[i];

				VkBool32 surf_support = VK_FALSE;
				if (vkGetPhysicalDeviceSurfaceSupportKHR(physical_device, i, surface, &surf_support) != VK_SUCCESS)
					continue;

				if ((qfp.queueFlags & VK_QUEUE_GRAPHICS_BIT) && (qfp.queueFlags & VK_QUEUE_COMPUTE_BIT) && surf_support)
				{
					qf_idx.graphics = i;
					qf_idx.present = i;
					qf_idx.compute = i;
					found = true;
					break;
				}
			}

			if (!found)
				return Error;

			g_context.qf_indices = qf_idx;
			return Success;
		}

		Result select_physical_device()
		{
			uint32_t pd_count = 0;
			if (vkEnumeratePhysicalDevices(g_context.instance, &pd_count, nullptr) != VK_SUCCESS)
				return Error;

			if (pd_count > 10)
				return Error;

			VkPhysicalDevice pds[10]{};

			if (vkEnumeratePhysicalDevices(g_context.instance, &pd_count, pds) != VK_SUCCESS)
				return Error;

			bool selected = false;
			uint32_t best_score = 0;
			VkPhysicalDevice selected_pd = VK_NULL_HANDLE;

			for (uint32_t i = 0; i < pd_count; i++)
			{
				VkPhysicalDevice pd = pds[i];

				auto score = score_physical_device(pd);
				if (score == 0)
					continue;

				if (required_family_properties(g_context.surface, pd) != Success)
					continue;

				if (score > best_score)
				{
					best_score = score;
					selected_pd = pd;
					continue;
				}
			}

			if (best_score == 0)
				return Error;

			g_context.physical_device = selected_pd;
			return Success;
		}

		Result create_device()
		{
			const float priority{1.0f};

			VkDeviceQueueCreateInfo queue_ci = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
												.queueFamilyIndex = g_context.qf_indices.graphics,
												.queueCount = 1,
												.pQueuePriorities = &priority};

			const char* extensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};

			VkDeviceCreateInfo device_ci = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
											.queueCreateInfoCount = 1,
											.pQueueCreateInfos = &queue_ci,
											.enabledExtensionCount = 1,
											.ppEnabledExtensionNames = extensions};

			if (vkCreateDevice(g_context.physical_device, &device_ci, nullptr, &g_context.device) != VK_SUCCESS)
				return Error;

			vkGetDeviceQueue(g_context.device, g_context.qf_indices.graphics, 0, &g_context.graphics_queue);

			return Success;
		}

	} // namespace

	Result init()
	{
		if (volkInitialize() != VK_SUCCESS)
			return Error;

		guard(create_instance());

		volkLoadInstance(g_context.instance);

		g_context.window = static_cast<SDL_Window*>(platform::get_window());

		if (!SDL_Vulkan_CreateSurface(g_context.window, g_context.instance, nullptr, &g_context.surface))
			return Error;

		guard(select_physical_device());
		guard(create_device());

		log(LogLevel::Trace, "GPU init");
		return Success;
	}

	void destroy()
	{
		vkDestroyDevice(g_context.device, nullptr);
		SDL_Vulkan_DestroySurface(g_context.instance, g_context.surface, nullptr);
		vkDestroyInstance(g_context.instance, nullptr);
		log(LogLevel::Trace, "GPU destroy");
	}

} // namespace olivia::gpu