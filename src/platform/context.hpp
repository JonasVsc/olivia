#pragma once

#include <SDL3/SDL_video.h>

namespace olivia::platform
{
	struct Context
	{
		SDL_Window* window = nullptr;
		bool quit = false;
	};

	extern Context g_context;
}