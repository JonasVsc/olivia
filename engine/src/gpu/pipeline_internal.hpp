#pragma once

#include <volk.h>

namespace olivia::gpu
{
	struct Pipeline_T
	{
		VkPipeline handle;
		VkFormat color_format;
		bool depth_test;
	};
} // namespace olivia::gpu
