#include "swapchain.hpp"
#include "context.hpp"

#include "platform/accessors.hpp"

#include "core/guard.hpp"
#include "core/defer.hpp"

#include <algorithm>

namespace olivia::gpu
{
	struct Swapchain_T
	{
		VkSwapchainKHR handle;

		VkImage* images;
		VkImageView* views;

		uint32_t size;

		VkSurfaceFormatKHR format;
		VkPresentModeKHR present_mode;
		VkExtent2D extent;
	};

} // namespace olivia::gpu

namespace olivia::gpu::swapchain
{
	namespace
	{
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
	}

	Result create(Swapchain& swapchain)
	{
		Context& ctx = g_context;

		VkSurfaceCapabilitiesKHR capabilities = {0};
		if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(ctx.physical_device, ctx.surface, &capabilities) != VK_SUCCESS)
			return Error;

		swapchain = static_cast<Swapchain>(calloc(1, sizeof(Swapchain_T)));

		if (!swapchain)
			return Error;

		defer_named(allocation_cleanup, free(swapchain));

		guard(choose_surface_extent(capabilities, swapchain->extent));

		guard(choose_surface_format(swapchain->format));

		guard(choose_swapchain_present_mode(swapchain->present_mode));

		uint32_t image_count = choose_swapchain_image_count(capabilities);

		VkSwapchainCreateInfoKHR swapchain_ci = {.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
												 .surface = ctx.surface,
												 .minImageCount = image_count,
												 .imageFormat = swapchain->format.format,
												 .imageColorSpace = swapchain->format.colorSpace,
												 .imageExtent = swapchain->extent,
												 .imageArrayLayers = 1,
												 .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
												 .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
												 .preTransform = capabilities.currentTransform,
												 .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
												 .presentMode = swapchain->present_mode,
												 .clipped = VK_TRUE,
												 .oldSwapchain = VK_NULL_HANDLE};

		if (vkCreateSwapchainKHR(ctx.device, &swapchain_ci, nullptr, &swapchain->handle) != VK_SUCCESS)
			return Error;

		defer_named(swapchain_cleanup, vkDestroySwapchainKHR(ctx.device, swapchain->handle, nullptr));

		if (vkGetSwapchainImagesKHR(ctx.device, swapchain->handle, &swapchain->size, nullptr) != VK_SUCCESS)
			return Error;

		swapchain->images = static_cast<VkImage*>(calloc(swapchain->size, sizeof(VkImage)));
		if (!swapchain->images)
			return Error;

		defer_named(images_cleanup, free(swapchain->images));

		if (vkGetSwapchainImagesKHR(ctx.device, swapchain->handle, &swapchain->size, swapchain->images) != VK_SUCCESS)
			return Error;

		swapchain->views = static_cast<VkImageView*>(calloc(swapchain->size, sizeof(VkImageView)));
		if (!swapchain->views)
			return Error;

		defer_named(views_cleanup, free(swapchain->views));

		uint32_t view_count = 0;
		for (uint32_t i = 0; i < swapchain->size; i++)
		{
			VkImageViewCreateInfo view_ci = {
				.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
				.image = swapchain->images[i],
				.viewType = VK_IMAGE_VIEW_TYPE_2D,
				.format = swapchain->format.format,
				.components = {VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY},
				.subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = 1}};
		
			if (vkCreateImageView(ctx.device, &view_ci, nullptr, &swapchain->views[i]) != VK_SUCCESS)
				break;

			view_count++;
		}

		if (view_count != swapchain->size)
		{
			while (view_count > 0)
				vkDestroyImageView(ctx.device, swapchain->views[view_count--], nullptr);
		}

		views_cleanup.dismiss();
		images_cleanup.dismiss();
		swapchain_cleanup.dismiss();
		allocation_cleanup.dismiss();
		return Success;
	}

	void destroy(Swapchain& swapchain)
	{
		Context& ctx = g_context;


		for (uint32_t i = 0; i < swapchain->size; i++)
			vkDestroyImageView(ctx.device, swapchain->views[i], nullptr);

		vkDestroySwapchainKHR(ctx.device, swapchain->handle, nullptr);

		free(swapchain);
		swapchain = nullptr;
	}

} // namespace olivia::gpu::swapchain