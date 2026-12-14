#pragma once

#include "core/types.hpp"

namespace olivia::gpu
{
	Result begin_frame();

	float frame_aspect_ratio();

	Result end_frame();

} // namespace olivia::gpu
