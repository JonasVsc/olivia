#pragma once

struct SDL_Window;

namespace olivia::platform
{
	struct Context
	{
		SDL_Window* window = nullptr;
		bool quit = false;
	};

	extern Context g_context;
}