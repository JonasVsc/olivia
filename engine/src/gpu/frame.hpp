#pragma once

#include "core/types.hpp"

namespace olivia::gpu
{
	constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;

	Result begin_frame();

	// After begin_frame succeeds, the previous use of this slot has completed.
	uint32_t frame_index();

	// Identifies the current recording across slot reuse. Zero outside a frame.
	uint64_t frame_serial();

	float frame_aspect_ratio();

	Result end_frame();

} // namespace olivia::gpu
