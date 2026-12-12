#include "init.hpp"
#include "context.hpp"

#include "platform/accessors.hpp"
#include "core/guard.hpp"
#include "core/defer.hpp"
#include "core/log.hpp"

#define VOLK_IMPLEMENTATION
#include <volk.h>

#include <SDL3/SDL_vulkan.h>
#include <scope_guard.hpp>
#include <algorithm>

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
				return Success;
			}

			int32_t width = 0;
			int32_t height = 0;

			if (!platform::get_size(width, height))
				return Error;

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

		Result create_swapchain()
		{
			Context& ctx = g_context;

			VkSurfaceCapabilitiesKHR capabilities = {0};
			if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(ctx.physical_device, ctx.surface, &capabilities) != VK_SUCCESS)
				return Error;

			guard(choose_surface_extent(capabilities, ctx.swapchain.extent));

			guard(choose_surface_format(ctx.swapchain.format));

			guard(choose_swapchain_present_mode(ctx.swapchain.present_mode));

			uint32_t image_count = choose_swapchain_image_count(capabilities);

			VkSwapchainCreateInfoKHR swapchain_ci = {.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
													 .surface = ctx.surface,
													 .minImageCount = image_count,
													 .imageFormat = ctx.swapchain.format.format,
													 .imageColorSpace = ctx.swapchain.format.colorSpace,
													 .imageExtent = ctx.swapchain.extent,
													 .imageArrayLayers = 1,
													 .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
													 .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
													 .preTransform = capabilities.currentTransform,
													 .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
													 .presentMode = ctx.swapchain.present_mode,
													 .clipped = VK_TRUE,
													 .oldSwapchain = VK_NULL_HANDLE};

			if (vkCreateSwapchainKHR(ctx.device, &swapchain_ci, nullptr, &ctx.swapchain.handle) != VK_SUCCESS)
				return Error;

			defer_named(swapchain_cleanup, vkDestroySwapchainKHR(ctx.device, ctx.swapchain.handle, nullptr));

			if (vkGetSwapchainImagesKHR(ctx.device, ctx.swapchain.handle, &ctx.swapchain.size, nullptr) != VK_SUCCESS)
				return Error;

			ctx.swapchain.images = static_cast<VkImage*>(calloc(ctx.swapchain.size, sizeof(VkImage)));
			if (!ctx.swapchain.images)
				return Error;

			defer_named(images_cleanup, free(ctx.swapchain.images));

			if (vkGetSwapchainImagesKHR(ctx.device, ctx.swapchain.handle, &ctx.swapchain.size, ctx.swapchain.images) != VK_SUCCESS)
				return Error;

			ctx.swapchain.views = static_cast<VkImageView*>(calloc(ctx.swapchain.size, sizeof(VkImageView)));
			if (!ctx.swapchain.views)
				return Error;

			defer_named(views_cleanup, free(ctx.swapchain.views));

			ctx.swapchain.semaphores = static_cast<VkSemaphore*>(calloc(ctx.swapchain.size, sizeof(VkSemaphore)));
			if (!ctx.swapchain.semaphores)
				return Error;

			defer_named(semaphores_cleanup, free(ctx.swapchain.semaphores));

			uint32_t view_count = 0;
			uint32_t semaphore_count = 0;
			for (uint32_t i = 0; i < ctx.swapchain.size; i++)
			{
				VkImageViewCreateInfo view_ci = {
					.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
					.image = ctx.swapchain.images[i],
					.viewType = VK_IMAGE_VIEW_TYPE_2D,
					.format = ctx.swapchain.format.format,
					.components = {VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY},
					.subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = 1}};

				if (vkCreateImageView(ctx.device, &view_ci, nullptr, &ctx.swapchain.views[i]) != VK_SUCCESS)
					break;

				VkSemaphoreCreateInfo semaphore_ci = {
					.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
				};

				if (vkCreateSemaphore(ctx.device, &semaphore_ci, nullptr, &ctx.swapchain.semaphores[i]) != VK_SUCCESS)
					break;

				view_count++;
				semaphore_count++;
			}

			if (view_count != ctx.swapchain.size && semaphore_count != ctx.swapchain.size)
			{
				while (view_count > 0)
					vkDestroyImageView(ctx.device, ctx.swapchain.views[view_count--], nullptr);

				while (semaphore_count > 0)
					vkDestroySemaphore(ctx.device, ctx.swapchain.semaphores[semaphore_count--], nullptr);
			}

			semaphores_cleanup.dismiss();
			views_cleanup.dismiss();
			images_cleanup.dismiss();
			swapchain_cleanup.dismiss();
			return Success;
		}

		Result create_frames()
		{
			Context& ctx = g_context;

			uint32_t frame_count = 0;
			for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++)
			{
				Frame& frame = ctx.frames[i];

				VkCommandPoolCreateInfo pool_ci = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
												   .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
												   .queueFamilyIndex = ctx.qf_indices.graphics};

				if (vkCreateCommandPool(ctx.device, &pool_ci, nullptr, &frame.pool) != VK_SUCCESS)
					return Error;

				VkCommandBufferAllocateInfo command_ci = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
														  .commandPool = frame.pool,
														  .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
														  .commandBufferCount = 1};

				if (vkAllocateCommandBuffers(ctx.device, &command_ci, &frame.commands) != VK_SUCCESS)
					return Error;

				VkSemaphoreCreateInfo semaphore_ci = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};

				VkFenceCreateInfo fence_ci = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, .flags = VK_FENCE_CREATE_SIGNALED_BIT};

				if (vkCreateSemaphore(ctx.device, &semaphore_ci, nullptr, &frame.image_semaphore) != VK_SUCCESS)
					return Error;

				if (vkCreateFence(ctx.device, &fence_ci, nullptr, &frame.in_flight_fence) != VK_SUCCESS)
					return Error;
			}

			if (frame_count != MAX_FRAMES_IN_FLIGHT)
			{
				while (frame_count > 0)
				{
					Frame& frame = ctx.frames[frame_count--];

					vkDestroySemaphore(ctx.device, frame.image_semaphore, NULL);
					vkDestroyFence(ctx.device, frame.in_flight_fence, NULL);
					vkDestroyCommandPool(ctx.device, frame.pool, NULL);
				}
			}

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
		guard(create_swapchain());
		guard(create_frames());

		log(LogLevel::Trace, "GPU init");
		return Success;
	}

	void destroy()
	{
		Context& ctx = g_context;

		vkDeviceWaitIdle(ctx.device);

		for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++)
		{
			vkDestroySemaphore(ctx.device, ctx.frames[i].image_semaphore, NULL);
			vkDestroyFence(ctx.device, ctx.frames[i].in_flight_fence, NULL);
			vkDestroyCommandPool(ctx.device, ctx.frames[i].pool, NULL);
		}

		for (uint32_t i = 0; i < ctx.swapchain.size; i++)
		{
			vkDestroySemaphore(ctx.device, ctx.swapchain.semaphores[i], nullptr);
			vkDestroyImageView(ctx.device, ctx.swapchain.views[i], nullptr);
		}

		vkDestroySwapchainKHR(ctx.device, ctx.swapchain.handle, nullptr);

		free(ctx.swapchain.semaphores);
		free(ctx.swapchain.views);

		vkDestroyDevice(ctx.device, nullptr);
		SDL_Vulkan_DestroySurface(ctx.instance, ctx.surface, nullptr);
		vkDestroyInstance(ctx.instance, nullptr);
		log(LogLevel::Trace, "GPU destroy");
	}

} // namespace olivia::gpu