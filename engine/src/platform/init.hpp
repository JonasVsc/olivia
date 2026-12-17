#pragma once

#include <olivia/result.hpp>

namespace olivia::platform
{
	Result init(const char* title, int width, int height);


	void destroy();

} // namespace olivia::platform