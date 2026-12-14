#pragma once

#include <volk.h>

namespace olivia::gpu
{
	struct PipelineLayout_T
	{
		VkPipelineLayout handle;
		uint32_t push_constant_size;
	};

} // namespace olivia::gpu
