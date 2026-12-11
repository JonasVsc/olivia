#pragma once

#include <cstdint>

namespace olivia::platform
{
	void* get_window();

	bool get_size(int32_t& width, int32_t& height);
}