#include "swapchain.hpp"
#include "context.hpp"

#include "core/defer.hpp"
#include "core/guard.hpp"
#include "platform/accessors.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace olivia::gpu
{
	namespace
	{
		Result choose_surface_format(VkSurfaceFormatKHR& format)
		{
			Context& ctx = g_context;

			uint32_t format_count = 0;
			if (vkGetPhysicalDeviceSurfaceFormatsKHR(ctx.physical_device, ctx.surface, &format_count, nullptr) != VK_SUCCESS)
				return Error;

			if (format_count == 0)
				return Error;

			VkSurfaceFormatKHR* formats = static_cast<VkSurfaceFormatKHR*>(std::calloc(format_count, sizeof(VkSurfaceFormatKHR)));
			if (!formats)
				return Error;

			defer(std::free(formats));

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

			if (vkGetPhysicalDeviceSurfacePresentModesKHR(ctx.physical_device, ctx.surface, &present_mode_count, nullptr) != VK_SUCCESS)
				return Error;

			if (present_mode_count == 0)
				return Error;

			VkPresentModeKHR* present_modes = static_cast<VkPresentModeKHR*>(std::calloc(present_mode_count, sizeof(VkPresentModeKHR)));
			if (!present_modes)
				return Error;

			defer(std::free(present_modes));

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

			int32_t width = 0;
			int32_t height = 0;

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

	} // namespace

	void destroy_swapchain(Swapchain& swapchain)
	{
		for (uint32_t i = 0; i < swapchain.size; i++)
		{
			if (swapchain.semaphores)
				vkDestroySemaphore(g_context.device, swapchain.semaphores[i], nullptr);
			if (swapchain.views)
				vkDestroyImageView(g_context.device, swapchain.views[i], nullptr);
		}

		std::free(swapchain.semaphores);
		std::free(swapchain.views);
		std::free(swapchain.images);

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

		sc.images = static_cast<VkImage*>(std::calloc(image_count, sizeof(VkImage)));
		if (!sc.images)
			return Error;

		if (vkGetSwapchainImagesKHR(ctx.device, sc.handle, &image_count, sc.images) != VK_SUCCESS)
			return Error;

		sc.size = image_count;
		sc.views = static_cast<VkImageView*>(std::calloc(sc.size, sizeof(VkImageView)));
		if (!sc.views)
			return Error;

		sc.semaphores = static_cast<VkSemaphore*>(std::calloc(sc.size, sizeof(VkSemaphore)));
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

	Result recreate_swapchain()
	{
		if (vkDeviceWaitIdle(g_context.device) != VK_SUCCESS)
			return Error;

		destroy_depth();
		return create_swapchain();
	}

} // namespace olivia::gpu
