#pragma once

#include "core/types.hpp"

namespace olivia::platform
{
	Result init(const char* title, int width, int height);

	bool should_quit();

	void destroy();

	void* get_window();

} // namespace olivia::platform