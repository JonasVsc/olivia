#pragma once

#include <olivia/result.hpp>

struct SDL_Window;

namespace olivia::platform
{
	Result init(const char* title, int width, int height);
	void destroy();

	void poll_events();
	Result wait_event();
	bool should_quit();

	bool is_minimized();
	bool get_size(int& width, int& height);
	SDL_Window* get_window();

} // namespace olivia::platform
