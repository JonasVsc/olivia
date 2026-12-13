#pragma once

#include "core/types.hpp"
#include "core/pool.hpp"

#include <volk.h>
#include <SDL3/SDL_vulkan.h>

constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;

namespace olivia::gpu
{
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
		SDL_Window* window;
		VkInstance instance;
		VkSurfaceKHR surface;
		VkPhysicalDevice physical_device;
		QueueFamilyIndices qf_indices;
		VkDevice device;
		VkQueue graphics_queue;

		Swapchain swapchain;
		Frame frames[MAX_FRAMES_IN_FLIGHT];

		MemoryPool pipeline_layout_pool;
		MemoryPool pipeline_pool;

		uint32_t frame_index;
		uint32_t image_index;

		bool swapchain_dirty;
	};

	extern Context g_context;

	Result recreate_swapchain();

} // namespace olivia::gpu
