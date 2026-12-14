#pragma once

#include "handles.hpp"

#include "core/types.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace olivia::gpu
{
	struct RenderingInfo
	{
		float clear_color[4] = {0.0f, 0.0f, 0.0f, 1.0f};
		bool depth_test = false;
	};

	// Copy between distinct buffers inside a frame, outside rendering. Size and offsets are in bytes.
	Result copy_buffer(Buffer source, Buffer destination, uint64_t size, uint64_t source_offset = 0, uint64_t destination_offset = 0);

	Result begin_rendering(const RenderingInfo& info);

	Result bind_pipeline(Pipeline pipeline);

	Result push_constants(PipelineLayout layout, std::span<const std::byte> data);

	// Register device-address access each frame before recording shader work.
	// For append-only uploads, specify the end of the referenced prefix in bytes.
	Result use_shader_buffer(Buffer buffer, uint64_t end = UINT64_MAX);

	// Bind 32-bit indices and draw one or more instances.
	Result draw_indexed(Buffer indices, uint32_t count, uint32_t instance_count = 1);

	void end_rendering();

} // namespace olivia::gpu
