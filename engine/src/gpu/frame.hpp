#pragma once

#include <olivia/result.hpp>

namespace olivia::gpu
{
	Result begin_frame();

	void clear_color(float red, float green, float blue, float alpha);

	Result end_frame();

} // namespace olivia::gpu
