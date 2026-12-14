#pragma once

#include "handles.hpp"

#include "core/types.hpp"

#include <cstdint>
#include <span>

namespace olivia::gpu
{
	struct PipelineCreateInfo
	{
		std::span<const uint32_t> shader;

		PipelineLayout layout = nullptr;
	};

} // namespace olivia::gpu

namespace olivia::gpu::pipeline
{
	Result create(const PipelineCreateInfo& info, Pipeline& pipeline);

	void destroy(Pipeline& pipeline);

} // namespace olivia::gpu::pipeline
