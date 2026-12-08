#include "init.hpp"

#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>

namespace olivia::platform
{
	struct Platform_T
	{
		bool initialized;

		uint32_t window_count;
	};

	static Platform_T s_platform{};

	namespace
	{
		bool is_initialized()
		{
			return s_platform.initialized;
		}

	} // namespace

	bool init()
	{
		if (platform::is_initialized())
			return true;

#ifdef linux
		if (!SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "x11"))
			return false;
#endif

		if (!SDL_Init(SDL_INIT_VIDEO))
			return false;

		s_platform.initialized = true;
		return true;
	}

	void quit()
	{
		SDL_Quit();
		s_platform.initialized = false;
	}

	void notify_window_create()
	{
		s_platform.window_count++;
	}

	void notify_window_destroy()
	{
		s_platform.window_count--;
		if (s_platform.window_count == 0)
			quit();
	}

} // namespace olivia::platform
