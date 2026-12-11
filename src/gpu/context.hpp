#pragma once

#include <volk.h>
#include <SDL3/SDL_vulkan.h>

namespace olivia::gpu
{
	struct QueueFamilyIndices
	{
		uint32_t graphics;
		uint32_t present;
		uint32_t compute;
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
	};

	extern Context g_context;

} // namespace olivia::gpu