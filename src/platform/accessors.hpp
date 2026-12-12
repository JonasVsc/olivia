#pragma once

#include <cstdint>

namespace olivia::platform
{
	bool should_quit();

	void* get_window();

	bool get_size(int32_t& width, int32_t& height);

	bool is_minimized();
}