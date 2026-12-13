#pragma once

#include "core/types.hpp"

#include <cstdint>
#include <span>

namespace olivia::gpu
{
	struct PipelineLayout_T;
	using PipelineLayout = PipelineLayout_T*;

	struct PipelineLayoutCreateInfo
	{
		uint32_t push_constant_size = 0;
	};

	struct Pipeline_T;
	using Pipeline = Pipeline_T*;

	struct PipelineCreateInfo
	{
		std::span<const uint32_t> shader;

		PipelineLayout layout = nullptr;
	};

} // namespace olivia::gpu

namespace olivia::gpu::pipeline_layout
{
	Result create(const PipelineLayoutCreateInfo& info, PipelineLayout& layout);

	void destroy(PipelineLayout& layout);

} // namespace olivia::gpu::pipeline_layout

namespace olivia::gpu::pipeline
{
	Result create(const PipelineCreateInfo& info, Pipeline& pipeline);

	void destroy(Pipeline& pipeline);

} // namespace olivia::gpu::pipeline
