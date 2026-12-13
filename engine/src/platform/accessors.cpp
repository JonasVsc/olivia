#include "accessors.hpp"
#include "context.hpp"

#include <SDL3/SDL_video.h>

namespace olivia::platform
{
	bool should_quit()
	{
		return g_context.quit;
	}

	void* get_window()
	{
		return g_context.window;
	}

	bool get_size(int32_t& width, int32_t& height)
	{
		return SDL_GetWindowSizeInPixels(g_context.window, &width, &height);
	}

	bool is_minimized()
	{
		return (SDL_GetWindowFlags(g_context.window) & SDL_WINDOW_MINIMIZED) != 0;
	}

} // namespace olivia::platform