#pragma once

#include "swapchain.hpp"
#include "handles.hpp"

#include "core/pool.hpp"

#include <cstdint>
#include <volk.h>

VK_DEFINE_HANDLE(VmaAllocator)

namespace olivia::gpu
{
	constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;

	struct Frame
	{
		VkCommandPool pool;
		VkCommandBuffer commands;
		VkSemaphore image_semaphore;
		VkFence in_flight_fence;
		uint64_t serial;
	};

	struct Context
	{
		VkInstance instance;
		VkSurfaceKHR surface;
		VkPhysicalDevice physical_device;
		VkDevice device;
		VkQueue graphics_queue;
		VmaAllocator allocator;
		VkDeviceSize max_buffer_size;

		Swapchain swapchain;
		Frame frames[MAX_FRAMES_IN_FLIGHT];

		MemoryPool buffer_pool;
		Buffer buffers;
		Buffer retired_buffers;

		MemoryPool pipeline_layout_pool;
		MemoryPool pipeline_pool;

		uint32_t frame_index;
		uint32_t image_index;
		uint64_t submitted_serial;
		uint64_t completed_serial;

		bool recording;
		bool rendering;
		bool swapchain_dirty;
	};

	extern Context g_context;

	void collect_buffers();

	void destroy_buffers();

} // namespace olivia::gpu
