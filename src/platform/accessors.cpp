#include "accessors.hpp"
#include "context.hpp"

namespace olivia::platform
{

	void* get_window()
	{
		return g_context.window;
	}

	bool get_size(int32_t& width, int32_t& height)
	{
		return SDL_GetWindowSizeInPixels(g_context.window, &width, &height);
	}

} // namespace olivia::platform