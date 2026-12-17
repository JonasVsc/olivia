#pragma once

#include <olivia/result.hpp>

#include <volk.h>
#include <vk_mem_alloc.h>

namespace olivia::gpu
{
	constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;

	struct QueueFamilyIndices
	{
		uint32_t graphics;
		uint32_t present;
		uint32_t compute;
	};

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

	struct Frame
	{
		VkCommandPool pool;
		VkCommandBuffer commands;
		VkSemaphore image_semaphore;
		VkFence in_flight_fence;
	};

	struct Context
	{
		VkInstance instance;
		VkSurfaceKHR surface;
		VkPhysicalDevice physical_device;
		QueueFamilyIndices qf_indices;
		VkDevice device;
		VmaAllocator allocator;
		VkQueue graphics_queue;

		Swapchain swapchain;
		Frame frames[MAX_FRAMES_IN_FLIGHT];

		uint32_t frame_index;
		uint32_t image_index;

		bool swapchain_dirty;
	};

	extern Context g_context;

	Result recreate_swapchain();

} // namespace olivia::gpu
