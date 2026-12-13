#pragma once

#include "core/types.hpp"

#include <span>

namespace olivia::gpu
{
	struct PipelineLayout_T;
	using PipelineLayout = PipelineLayout_T*;

	struct PipelineLayoutCreateInfo
	{
		// Size in bytes, shared by the vertex and fragment stages.
		uint32_t push_constant_size = 0;
	};

	struct Pipeline_T;
	using Pipeline = Pipeline_T*;

	struct PipelineCreateInfo
	{
		// SPIR-V module with "vertexMain" and "fragmentMain" entry points.
		std::span<const uint32_t> shader;

		// Required during creation. The caller owns the layout.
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
	// Pass a null handle. The pipeline targets the current swapchain format.
	Result create(const PipelineCreateInfo& info, Pipeline& pipeline);

	// Destroy after GPU use has finished and before GPU shutdown.
	void destroy(Pipeline& pipeline);

} // namespace olivia::gpu::pipeline
