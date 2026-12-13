#pragma once

#include "swapchain.hpp"

#include "core/pool.hpp"

#include <cstdint>
#include <volk.h>

namespace olivia::gpu
{
	constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;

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

} // namespace olivia::gpu
