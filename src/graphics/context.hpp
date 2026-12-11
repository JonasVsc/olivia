#pragma once

#include "gpu/swapchain.hpp"

namespace olivia::graphics
{
	struct Context
	{
		gpu::Swapchain swapchain;
	};

	extern Context g_context;

} // namespace olivia::graphics