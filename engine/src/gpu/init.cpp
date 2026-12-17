#include "init.hpp"
#include "internal.hpp"

#include "core/defer.hpp"
#include "core/guard.hpp"
#include "core/log.hpp"
#include "platform/platform.hpp"

#include <SDL3/SDL_vulkan.h>
#include <algorithm>
#include <cstdlib>

namespace olivia::gpu
{
	Context g_context = {0};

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

			VkPhysicalDeviceDynamicRenderingFeatures rendering = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES};
			VkPhysicalDeviceFeatures2 features = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &rendering};
			vkGetPhysicalDeviceFeatures2(physical_device, &features);
			if (!rendering.dynamicRendering)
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

			auto qfp_array = static_cast<VkQueueFamilyProperties*>(calloc(qfp_count, sizeof(VkQueueFamilyProperties)));
			if (!qfp_array)
				return Error;

			defer(free(qfp_array));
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
				g_context.qf_indices = indices;
			}

			if (best_score == 0)
				return Error;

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

			VkPhysicalDeviceDynamicRenderingFeatures rendering = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES,
																 .dynamicRendering = VK_TRUE};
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
			vkGetDeviceQueue(g_context.device, g_context.qf_indices.graphics, 0, &g_context.graphics_queue);

			return Success;
		}

		Result create_allocator()
		{
			Context& ctx = g_context;
			VmaAllocatorCreateInfo allocator_ci = {};
			allocator_ci.physicalDevice = ctx.physical_device;
			allocator_ci.device = ctx.device;
			allocator_ci.instance = ctx.instance;
			allocator_ci.vulkanApiVersion = VK_API_VERSION_1_3;

			VmaVulkanFunctions functions = {};
			if (vmaImportVulkanFunctionsFromVolk(&allocator_ci, &functions) != VK_SUCCESS)
				return Error;
			allocator_ci.pVulkanFunctions = &functions;

			VmaAllocator allocator;
			if (vmaCreateAllocator(&allocator_ci, &allocator) != VK_SUCCESS)
				return Error;

			ctx.allocator = allocator;
			return Success;
		}

		Result choose_surface_format(VkSurfaceFormatKHR& format)
		{
			Context& ctx = g_context;

			uint32_t format_count = 0;
			if (vkGetPhysicalDeviceSurfaceFormatsKHR(ctx.physical_device, ctx.surface, &format_count, NULL) != VK_SUCCESS)
				return Error;

			if (format_count == 0)
				return Error;

			VkSurfaceFormatKHR* formats = static_cast<VkSurfaceFormatKHR*>(calloc(format_count, sizeof(VkSurfaceFormatKHR)));
			if (!formats)
				return Error;

			defer(free(formats));

			if (vkGetPhysicalDeviceSurfaceFormatsKHR(ctx.physical_device, ctx.surface, &format_count, formats) != VK_SUCCESS)
				return Error;

			for (uint32_t i = 0; i < format_count; i++)
			{
				if (formats[i].format == VK_FORMAT_B8G8R8A8_SRGB && formats[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
				{
					format = formats[i];
					return Success;
				}
			}

			format = formats[0];
			return Success;
		}

		Result choose_swapchain_present_mode(VkPresentModeKHR& present_mode)
		{
			Context& ctx = g_context;

			if (present_mode == VK_PRESENT_MODE_FIFO_KHR)
				return Success;

			uint32_t present_mode_count = 0;

			if (vkGetPhysicalDeviceSurfacePresentModesKHR(ctx.physical_device, ctx.surface, &present_mode_count, NULL) != VK_SUCCESS)
				return Error;

			if (present_mode_count == 0)
				return Error;

			VkPresentModeKHR* present_modes = static_cast<VkPresentModeKHR*>(calloc(present_mode_count, sizeof(VkPresentModeKHR)));
			if (!present_modes)
				return Error;

			defer(free(present_modes));

			if (vkGetPhysicalDeviceSurfacePresentModesKHR(ctx.physical_device, ctx.surface, &present_mode_count, present_modes) != VK_SUCCESS)
				return Error;

			for (uint32_t i = 0; i < present_mode_count; i++)
			{
				if (present_modes[i] == VK_PRESENT_MODE_MAILBOX_KHR)
				{
					present_mode = VK_PRESENT_MODE_MAILBOX_KHR;
					return Success;
				}
			}

			present_mode = VK_PRESENT_MODE_FIFO_KHR;
			return Success;
		}

		Result choose_surface_extent(const VkSurfaceCapabilitiesKHR& capabilities, VkExtent2D& extent)
		{
			if (capabilities.currentExtent.width != UINT32_MAX)
			{
				extent = capabilities.currentExtent;
				return extent.width && extent.height ? Success : SkipFrame;
			}

			int width = 0;
			int height = 0;

			if (!platform::get_size(width, height))
				return Error;

			if (width <= 0 || height <= 0)
				return SkipFrame;

			VkExtent2D actual_extent = {static_cast<uint32_t>(width), static_cast<uint32_t>(height)};

			actual_extent.width = std::clamp<uint32_t>(actual_extent.width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
			actual_extent.height = std::clamp<uint32_t>(actual_extent.height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);

			extent = actual_extent;
			return Success;
		}

		uint32_t choose_swapchain_image_count(const VkSurfaceCapabilitiesKHR& capabilities)
		{
			uint32_t image_count = capabilities.minImageCount + 1;

			if (capabilities.maxImageCount > 0 && image_count > capabilities.maxImageCount)
			{
				return capabilities.maxImageCount;
			}

			return image_count;
		}

		void destroy_swapchain(Swapchain& swapchain)
		{
			for (uint32_t i = 0; i < swapchain.size; i++)
			{
				if (swapchain.semaphores)
					vkDestroySemaphore(g_context.device, swapchain.semaphores[i], nullptr);
				if (swapchain.views)
					vkDestroyImageView(g_context.device, swapchain.views[i], nullptr);
			}

			free(swapchain.semaphores);
			free(swapchain.views);
			free(swapchain.images);

			vkDestroySwapchainKHR(g_context.device, swapchain.handle, nullptr);

			swapchain = {};
		}

		Result create_swapchain()
		{
			Context& ctx = g_context;
			
			Swapchain sc{};

			defer_named(sc_fail, destroy_swapchain(sc));

			VkSurfaceCapabilitiesKHR capabilities = {0};
			if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(ctx.physical_device, ctx.surface, &capabilities) != VK_SUCCESS)
				return Error;

			guard(choose_surface_extent(capabilities, sc.extent));

			guard(choose_surface_format(sc.format));

			guard(choose_swapchain_present_mode(sc.present_mode));

			uint32_t image_count = choose_swapchain_image_count(capabilities);

			VkSwapchainCreateInfoKHR swapchain_ci = {.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
													 .surface = ctx.surface,
													 .minImageCount = image_count,
													 .imageFormat = sc.format.format,
													 .imageColorSpace = sc.format.colorSpace,
													 .imageExtent = sc.extent,
													 .imageArrayLayers = 1,
													 .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
													 .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
													 .preTransform = capabilities.currentTransform,
													 .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
													 .presentMode = sc.present_mode,
													 .clipped = VK_TRUE,
													 .oldSwapchain = ctx.swapchain.handle};

			if (vkCreateSwapchainKHR(ctx.device, &swapchain_ci, nullptr, &sc.handle) != VK_SUCCESS)
				return Error;

			if (vkGetSwapchainImagesKHR(ctx.device, sc.handle, &image_count, nullptr) != VK_SUCCESS)
				return Error;

			sc.images = static_cast<VkImage*>(calloc(image_count, sizeof(VkImage)));
			if (!sc.images)
				return Error;

			if (vkGetSwapchainImagesKHR(ctx.device, sc.handle, &image_count, sc.images) != VK_SUCCESS)
				return Error;

			sc.size = image_count;
			sc.views = static_cast<VkImageView*>(calloc(sc.size, sizeof(VkImageView)));
			if (!sc.views)
				return Error;

			sc.semaphores = static_cast<VkSemaphore*>(calloc(sc.size, sizeof(VkSemaphore)));
			if (!sc.semaphores)
				return Error;

			for (uint32_t i = 0; i < sc.size; i++)
			{
				VkImageViewCreateInfo view_ci = {
					.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
					.image = sc.images[i],
					.viewType = VK_IMAGE_VIEW_TYPE_2D,
					.format = sc.format.format,
					.components = {VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY},
					.subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = 1}};

				VkImageView view;
				if (vkCreateImageView(ctx.device, &view_ci, nullptr, &view) != VK_SUCCESS)
					return Error;
				sc.views[i] = view;

				VkSemaphoreCreateInfo semaphore_ci = {
					.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
				};

				VkSemaphore semaphore;
				if (vkCreateSemaphore(ctx.device, &semaphore_ci, nullptr, &semaphore) != VK_SUCCESS)
					return Error;
				sc.semaphores[i] = semaphore;
			}

			sc_fail.dismiss();

			destroy_swapchain(ctx.swapchain);

			ctx.swapchain = sc;
			ctx.swapchain_dirty = false;
			return Success;
		}

		Result create_frames()
		{
			Context& ctx = g_context;

			for (Frame& frame : ctx.frames)
			{
				VkCommandPoolCreateInfo pool_ci = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
												   .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
												   .queueFamilyIndex = ctx.qf_indices.graphics};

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

		VkSurfaceKHR surface;
		if (!SDL_Vulkan_CreateSurface(platform::get_window(), g_context.instance, nullptr, &surface))
			return Error;
		g_context.surface = surface;

		guard(select_physical_device());
		guard(create_device());
		guard(create_allocator());
		const auto swapchain_result = create_swapchain();
		if (swapchain_result == Error)
			return Error;
		g_context.swapchain_dirty = swapchain_result == SkipFrame;
		guard(create_frames());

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

			for (const Frame& frame : ctx.frames)
			{
				vkDestroySemaphore(ctx.device, frame.image_semaphore, nullptr);
				vkDestroyFence(ctx.device, frame.in_flight_fence, nullptr);
				vkDestroyCommandPool(ctx.device, frame.pool, nullptr);
			}

			destroy_swapchain(ctx.swapchain);
			if (ctx.allocator)
				vmaDestroyAllocator(ctx.allocator);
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
		vkDeviceWaitIdle(g_context.device);
	}

	Result recreate_swapchain()
	{
		if (vkDeviceWaitIdle(g_context.device) != VK_SUCCESS)
			return Error;

		return create_swapchain();
	}

} // namespace olivia::gpu
