#include "swapchain.hpp"

#include "core/types.hpp"

#include "platform/window.hpp"

#include "gpu/device.hpp"
#include "gpu/surface.hpp"

#include <volk.h>

#include <cstdlib>
#include <algorithm>
#include <scope_guard.hpp>

namespace olivia::gpu
{
	struct Swapchain_T
	{
		platform::Window window;
		Device device;
		Surface surface;

		VkSwapchainKHR handle;

		VkImage* images;
		VkImageView* views;

		uint32_t size;

		VkSurfaceFormatKHR format;
		VkPresentModeKHR present_mode;
		VkExtent2D extent;

		bool vsync;
	};

} // namespace olivia::gpu

namespace olivia::gpu::swapchain
{
	namespace
	{
		Result choose_surface_format(VkPhysicalDevice physical_device, VkSurfaceKHR surface, VkSurfaceFormatKHR* format)
		{
			uint32_t format_count = 0;
			if (vkGetPhysicalDeviceSurfaceFormatsKHR(physical_device, surface, &format_count, NULL) != VK_SUCCESS)
				return Error;

			if (format_count == 0)
				return Error;

			VkSurfaceFormatKHR* formats = static_cast<VkSurfaceFormatKHR*>(calloc(format_count, sizeof(VkSurfaceFormatKHR)));
			if (!formats)
				return Error;
			auto sg_formats = sg::make_scope_guard([formats]() noexcept { free(formats); });

			if (vkGetPhysicalDeviceSurfaceFormatsKHR(physical_device, surface, &format_count, formats) != VK_SUCCESS)
				return Error;

			for (uint32_t i = 0; i < format_count; i++)
			{
				if (formats[i].format == VK_FORMAT_B8G8R8A8_SRGB && formats[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
				{
					*format = formats[i];
					return Success;
				}
			}

			*format = formats[0];
			return Success;
		}

		Result choose_swapchain_present_mode(VkPhysicalDevice physical_device, VkSurfaceKHR surface, VkPresentModeKHR* present_mode)
		{
			if (*present_mode == VK_PRESENT_MODE_FIFO_KHR)
				return Success;

			uint32_t present_mode_count = 0;

			if (vkGetPhysicalDeviceSurfacePresentModesKHR(physical_device, surface, &present_mode_count, NULL) != VK_SUCCESS)
				return Error;

			if (present_mode_count == 0)
				return Error;

			VkPresentModeKHR* present_modes = static_cast<VkPresentModeKHR*>(calloc(present_mode_count, sizeof(VkPresentModeKHR)));
			if (!present_modes)
				return Error;
			auto sg_prmodes = sg::make_scope_guard([present_modes]() noexcept { free(present_modes); });

			if (vkGetPhysicalDeviceSurfacePresentModesKHR(physical_device, surface, &present_mode_count, present_modes) != VK_SUCCESS)
				return Error;

			for (uint32_t i = 0; i < present_mode_count; i++)
			{
				if (present_modes[i] == VK_PRESENT_MODE_MAILBOX_KHR)
				{
					*present_mode = VK_PRESENT_MODE_MAILBOX_KHR;
					return Success;
				}
			}

			*present_mode = VK_PRESENT_MODE_FIFO_KHR;
			return Success;
		}

		Result choose_surface_extent(const VkSurfaceCapabilitiesKHR& capabilities, platform::Window window, VkExtent2D* extent)
		{

			if (capabilities.currentExtent.width != UINT32_MAX)
			{
				*extent = capabilities.currentExtent;
				return Success;
			}

			int width = 0;
			int height = 0;

			if (!platform::window::get_size(window, &width, &height))
				return Error;

			VkExtent2D actual_extent = {static_cast<uint32_t>(width), static_cast<uint32_t>(height)};

			actual_extent.width = std::clamp<uint32_t>(actual_extent.width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
			actual_extent.height = std::clamp<uint32_t>(actual_extent.height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);

			*extent = actual_extent;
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

		Result create_swapchain(Swapchain swapchain)
		{
			auto dvc_handle = static_cast<VkDevice>(device::get_handle(swapchain->device));
			auto pdvc_handle = static_cast<VkPhysicalDevice>(device::get_physical_handle(swapchain->device));
			auto surf_handle = static_cast<VkSurfaceKHR>(surface::get_handle(swapchain->surface));

			VkSurfaceCapabilitiesKHR capabilities = {0};
			if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(pdvc_handle, surf_handle, &capabilities) != VK_SUCCESS)
				return Error;

			if (choose_surface_extent(capabilities, swapchain->window, &swapchain->extent) != Success)
				return Error;

			if (choose_surface_format(pdvc_handle, surf_handle, &swapchain->format) != Success)
				return Error;

			if (swapchain->vsync)
				swapchain->present_mode = VK_PRESENT_MODE_FIFO_KHR;

			if (choose_swapchain_present_mode(pdvc_handle, surf_handle, &swapchain->present_mode) != Success)
				return Error;

			uint32_t image_count = choose_swapchain_image_count(capabilities);

			VkSwapchainCreateInfoKHR swapchain_ci = {.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
													 .surface = surf_handle,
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

			if (vkCreateSwapchainKHR(dvc_handle, &swapchain_ci, nullptr, &swapchain->handle) != VK_SUCCESS)
				return Error;

			auto sg_swapchain = sg::make_scope_guard([dvc_handle, swapchain]() noexcept { vkDestroySwapchainKHR(dvc_handle, swapchain->handle, nullptr); });

			if (vkGetSwapchainImagesKHR(dvc_handle, swapchain->handle, &swapchain->size, nullptr) != VK_SUCCESS)
				return Error;

			swapchain->images = static_cast<VkImage*>(calloc(swapchain->size, sizeof(VkImage)));
			if (!swapchain->images)
				return Error;

			auto sg_images = sg::make_scope_guard([swapchain]() noexcept { free(swapchain->images); });

			if (vkGetSwapchainImagesKHR(dvc_handle, swapchain->handle, &swapchain->size, swapchain->images) != VK_SUCCESS)
				return Error;

			sg_images.dismiss();
			sg_swapchain.dismiss();
			return Success;
		}

	} // namespace

	Result create(Device device, const SwapchainCreateInfo& create_info, Swapchain* swapchain)
	{
		if (!device || !swapchain)
			return Error;

		if (!create_info.window || !create_info.surface)
			return Error;

		Swapchain sc = static_cast<Swapchain>(calloc(1, sizeof(Swapchain_T)));
		if (!sc)
			return Error;

		auto sg_alloc = sg::make_scope_guard([sc]() noexcept { free(sc); });

		sc->device = device;
		sc->window = create_info.window;
		sc->surface = create_info.surface;
		sc->vsync = create_info.vsync;

		if (create_swapchain(sc) != Success)
			return Error;

		*swapchain = sc;
		sc = nullptr;

		destroy(sc);

		sg_alloc.dismiss();
		return Success;
	}

	void destroy(Swapchain swapchain)
	{
		if (!swapchain)
			return;

		auto dvc = static_cast<VkDevice>(device::get_handle(swapchain->device));

		vkDestroySwapchainKHR(dvc, swapchain->handle, nullptr);

		free(swapchain->images);
		free(swapchain);
	}

} // namespace olivia::gpu::swapchain