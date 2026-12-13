#pragma once

#include "core/types.hpp"

#include <cstdint>
#include <volk.h>

namespace olivia::gpu
{
	struct Swapchain
	{
		VkSwapchainKHR handle;

		VkImage* images;
		VkImageView* views;
		VkSemaphore* semaphores;

		uint32_t size;

		VkSurfaceFormatKHR format;
		VkPresentModeKHR present_mode;
		VkExtent2D extent;
	};

	Result create_swapchain();

	void destroy_swapchain(Swapchain& swapchain);

	Result recreate_swapchain();

} // namespace olivia::gpu
