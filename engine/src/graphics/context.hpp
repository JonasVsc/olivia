#pragma once

#include "camera.hpp"

namespace olivia::graphics
{
	struct Context
	{
		Camera camera{};
	};

	extern Context g_context;

} // namespace olivia::graphics
