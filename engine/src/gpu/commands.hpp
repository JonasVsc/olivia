#pragma once

#include "handles.hpp"

#include "core/types.hpp"

#include <cstdint>

namespace olivia::gpu
{
	struct RenderingInfo
	{
		float clear_color[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	};

	// Copy between distinct buffers inside a frame, outside rendering. Size and offsets are in bytes.
	Result copy_buffer(Buffer source, Buffer destination, uint64_t size, uint64_t source_offset = 0, uint64_t destination_offset = 0);

	void begin_rendering(const RenderingInfo& info);

	void end_rendering();

} // namespace olivia::gpu
