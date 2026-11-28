#pragma once

#include <cstdint>

namespace olivia
{
	enum Result : uint8_t;

	struct Window_T;
	using Window = Window_T*;

	struct Surface_T;
	using Surface = Surface_T*;

	struct GPU_T;
	using GPU = GPU_T*;
}

namespace olivia::surface
{
	Result create(Window window, GPU gpu, Surface* surface);

	void destroy(Surface surface);
}