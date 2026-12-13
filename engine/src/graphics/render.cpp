#include "render.hpp"

#include "gpu/commands.hpp"

namespace olivia::graphics
{
	void render()
	{
		gpu::begin_rendering({.clear_color{0.1f, 0.1f, 0.1f, 1.0f}});

		gpu::end_rendering();
	}
}