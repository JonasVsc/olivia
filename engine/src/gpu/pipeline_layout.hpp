#pragma once

#include "handles.hpp"

#include "core/types.hpp"

#include <cstdint>

namespace olivia::gpu
{
	struct PipelineLayoutCreateInfo
	{
		uint32_t push_constant_size = 0;
	};

} // namespace olivia::gpu

namespace olivia::gpu::pipeline_layout
{
	Result create(const PipelineLayoutCreateInfo& info, PipelineLayout& layout);

	void destroy(PipelineLayout& layout);

} // namespace olivia::gpu::pipeline_layout
