#include "init.hpp"
#include "context.hpp"
#include "swapchain.hpp"

#include "platform/accessors.hpp"
#include "core/guard.hpp"
#include "core/defer.hpp"
#include "core/log.hpp"
#include "core/pool.hpp"

#include <volk.h>
#include <vk_mem_alloc.h>

#include <SDL3/SDL_vulkan.h>
#include <cstdint>
#include <cstdlib>

namespace olivia::gpu
{
	Context g_context = {0};

	namespace
	{
		struct QueueFamilyIndices
		{
			uint32_t graphics;
			uint32_t present;
			uint32_t compute;
		};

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

			VkInstance instance;
			if (vkCreateInstance(&instance_ci, nullptr, &instance) != VK_SUCCESS)
				return Error;

			g_context.instance = instance;
			return Success;
		}

		uint32_t score_physical_device(VkPhysicalDevice physical_device)
		{
			VkPhysicalDeviceProperties properties;
			vkGetPhysicalDeviceProperties(physical_device, &properties);

			// hard requirements

			if (properties.apiVersion < VK_API_VERSION_1_3)
				return 0;

			VkPhysicalDeviceBufferDeviceAddressFeatures address = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES};
			VkPhysicalDeviceDynamicRenderingFeatures rendering = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES, .pNext = &address};
			VkPhysicalDeviceFeatures2 features = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &rendering};
			vkGetPhysicalDeviceFeatures2(physical_device, &features);
			if (!rendering.dynamicRendering || !address.bufferDeviceAddress)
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

		Result find_queue_families(VkSurfaceKHR surface, VkPhysicalDevice physical_device, QueueFamilyIndices& indices)
		{
			uint32_t qfp_count = 0;
			vkGetPhysicalDeviceQueueFamilyProperties(physical_device, &qfp_count, nullptr);

			auto qfp_array = static_cast<VkQueueFamilyProperties*>(std::calloc(qfp_count, sizeof(VkQueueFamilyProperties)));
			if (!qfp_array)
				return Error;

			defer(std::free(qfp_array));
			vkGetPhysicalDeviceQueueFamilyProperties(physical_device, &qfp_count, qfp_array);

			for (uint32_t i = 0; i < qfp_count; i++)
			{
				auto qfp = qfp_array[i];

				VkBool32 surf_support = VK_FALSE;
				if (vkGetPhysicalDeviceSurfaceSupportKHR(physical_device, i, surface, &surf_support) != VK_SUCCESS)
					continue;

				if ((qfp.queueFlags & VK_QUEUE_GRAPHICS_BIT) && (qfp.queueFlags & VK_QUEUE_COMPUTE_BIT) && surf_support)
				{
					indices = {.graphics = i, .present = i, .compute = i};
					return Success;
				}
			}

			return Error;
		}

		Result select_physical_device(QueueFamilyIndices& qf_indices)
		{
			uint32_t pd_count = 0;
			if (vkEnumeratePhysicalDevices(g_context.instance, &pd_count, nullptr) != VK_SUCCESS)
				return Error;

			if (pd_count > 10)
				return Error;

			VkPhysicalDevice pds[10]{};

			if (vkEnumeratePhysicalDevices(g_context.instance, &pd_count, pds) != VK_SUCCESS)
				return Error;

			uint32_t best_score = 0;

			for (uint32_t i = 0; i < pd_count; i++)
			{
				VkPhysicalDevice pd = pds[i];

				auto score = score_physical_device(pd);
				if (score <= best_score)
					continue;

				QueueFamilyIndices indices;
				if (find_queue_families(g_context.surface, pd, indices) != Success)
					continue;

				best_score = score;
				g_context.physical_device = pd;
				qf_indices = indices;
			}

			if (best_score == 0)
				return Error;

			return Success;
		}

		Result create_device(const QueueFamilyIndices& qf_indices)
		{
			const float priority{1.0f};

			VkDeviceQueueCreateInfo queue_ci = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
												.queueFamilyIndex = qf_indices.graphics,
												.queueCount = 1,
												.pQueuePriorities = &priority};

			const char* extensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};

			VkPhysicalDeviceBufferDeviceAddressFeatures address = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES,
																   .bufferDeviceAddress = VK_TRUE};

			VkPhysicalDeviceDynamicRenderingFeatures rendering = {
				.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES, .pNext = &address, .dynamicRendering = VK_TRUE};

			VkDeviceCreateInfo device_ci = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
											.pNext = &rendering,
											.queueCreateInfoCount = 1,
											.pQueueCreateInfos = &queue_ci,
											.enabledExtensionCount = 1,
											.ppEnabledExtensionNames = extensions};

			VkDevice device;
			if (vkCreateDevice(g_context.physical_device, &device_ci, nullptr, &device) != VK_SUCCESS)
				return Error;

			g_context.device = device;
			vkGetDeviceQueue(g_context.device, qf_indices.graphics, 0, &g_context.graphics_queue);

			return Success;
		}

		Result create_allocator()
		{
			Context& ctx = g_context;
			VkPhysicalDeviceMaintenance4Properties limits = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_4_PROPERTIES};
			VkPhysicalDeviceProperties2 properties = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &limits};
			vkGetPhysicalDeviceProperties2(ctx.physical_device, &properties);
			ctx.max_buffer_size = limits.maxBufferSize;

			VmaVulkanFunctions functions{};
			VmaAllocatorCreateInfo allocator_ci = {.flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT,
												   .physicalDevice = ctx.physical_device,
												   .device = ctx.device,
												   .pVulkanFunctions = &functions,
												   .instance = ctx.instance,
												   .vulkanApiVersion = VK_API_VERSION_1_3};

			if (vmaImportVulkanFunctionsFromVolk(&allocator_ci, &functions) != VK_SUCCESS)
				return Error;

			VmaAllocator allocator;
			if (vmaCreateAllocator(&allocator_ci, &allocator) != VK_SUCCESS)
				return Error;

			ctx.allocator = allocator;
			return Success;
		}

		Result create_frames(const QueueFamilyIndices& qf_indices)
		{
			Context& ctx = g_context;

			for (Frame& frame : ctx.frames)
			{
				VkCommandPoolCreateInfo pool_ci = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
												   .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
												   .queueFamilyIndex = qf_indices.graphics};

				VkCommandPool pool;
				if (vkCreateCommandPool(ctx.device, &pool_ci, nullptr, &pool) != VK_SUCCESS)
					return Error;
				frame.pool = pool;

				VkCommandBufferAllocateInfo command_ci = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
														  .commandPool = frame.pool,
														  .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
														  .commandBufferCount = 1};

				if (vkAllocateCommandBuffers(ctx.device, &command_ci, &frame.commands) != VK_SUCCESS)
					return Error;

				VkSemaphoreCreateInfo semaphore_ci = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};

				VkFenceCreateInfo fence_ci = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, .flags = VK_FENCE_CREATE_SIGNALED_BIT};

				VkSemaphore semaphore;
				if (vkCreateSemaphore(ctx.device, &semaphore_ci, nullptr, &semaphore) != VK_SUCCESS)
					return Error;
				frame.image_semaphore = semaphore;

				VkFence fence;
				if (vkCreateFence(ctx.device, &fence_ci, nullptr, &fence) != VK_SUCCESS)
					return Error;
				frame.in_flight_fence = fence;
			}

			return Success;
		}

	} // namespace

	Result init()
	{
		if (g_context.instance)
			return Error;

		if (volkInitialize() != VK_SUCCESS)
			return Error;

		defer_named(rollback, destroy());
		guard(create_instance());

		volkLoadInstance(g_context.instance);

		auto* window = static_cast<SDL_Window*>(platform::get_window());

		VkSurfaceKHR surface;
		if (!SDL_Vulkan_CreateSurface(window, g_context.instance, nullptr, &surface))
			return Error;
		g_context.surface = surface;

		QueueFamilyIndices qf_indices{};
		guard(select_physical_device(qf_indices));
		guard(create_device(qf_indices));
		guard(create_allocator());

		if (create_swapchain() != Success)
			return Error;

		guard(create_frames(qf_indices));

		guard(pool::create(g_context.buffer_pool));
		guard(pool::create(g_context.pipeline_layout_pool));
		guard(pool::create(g_context.pipeline_pool));

		log(LogLevel::Trace, "GPU init");
		rollback.dismiss();
		return Success;
	}

	void destroy()
	{
		Context& ctx = g_context;

		if (ctx.device)
		{
			vkDeviceWaitIdle(ctx.device);

			pool::destroy(ctx.pipeline_pool);
			pool::destroy(ctx.pipeline_layout_pool);
			destroy_buffers();
			destroy_depth();
			pool::destroy(ctx.buffer_pool);

			if (ctx.allocator)
				vmaDestroyAllocator(ctx.allocator);

			for (const Frame& frame : ctx.frames)
			{
				vkDestroySemaphore(ctx.device, frame.image_semaphore, nullptr);
				vkDestroyFence(ctx.device, frame.in_flight_fence, nullptr);
				vkDestroyCommandPool(ctx.device, frame.pool, nullptr);
			}

			destroy_swapchain(ctx.swapchain);
			vkDestroyDevice(ctx.device, nullptr);
		}

		if (ctx.surface)
			SDL_Vulkan_DestroySurface(ctx.instance, ctx.surface, nullptr);
		if (ctx.instance)
			vkDestroyInstance(ctx.instance, nullptr);

		volkFinalize();
		ctx = {};
		log(LogLevel::Trace, "GPU destroy");
	}

	void wait()
	{
		Context& ctx = g_context;
		if (ctx.device && vkDeviceWaitIdle(ctx.device) == VK_SUCCESS)
		{
			ctx.completed_serial = ctx.submitted_serial;
			collect_buffers();
		}
	}

} // namespace olivia::gpu
