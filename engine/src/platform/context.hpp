#pragma once

#include "input.hpp"

struct SDL_Window;

namespace olivia::platform
{
	struct Context
	{
		SDL_Window* window = nullptr;
		bool quit = false;
		Input input{};
		bool accept_input = true;
		float cursor_x = 0;
		float cursor_y = 0;
	};

	extern Context g_context;
}
