#include "window.hpp"
#include "init.hpp"

#include "core/types.hpp"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_video.h>
#include <SDL3/SDL_vulkan.h>

#include <scope_guard.hpp>

namespace olivia::platform
{
	struct Window_T
	{
		SDL_Window* handle;
		bool close;
	};

} // namespace olivia::platform

namespace olivia::platform::window
{
	Result create(const WindowCreateInfo& create_info, Window* window)
	{
		if (!window || create_info.width <= 0 || create_info.height <= 0 || !create_info.title)
			return Error;

		if (!platform::init())
			return Error;

		auto win = static_cast<Window>(calloc(1, sizeof(Window_T)));

		if (!win)
			return Error;

		auto sg_win = sg::make_scope_guard([win]() { free(win); });

		SDL_Window* win_handle = SDL_CreateWindow(create_info.title, create_info.width, create_info.height, SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE);

		if (!win_handle)
			return Error;

		win->handle = win_handle;
		win->close = false;

		*window = win;

		platform::notify_window_create();

		sg_win.dismiss();
		return Success;
	}

	void destroy(Window window)
	{
		if (!window)
			return;

		SDL_DestroyWindow(window->handle);

		platform::notify_window_destroy();

		free(window);
	}

	void poll_events(Window window)
	{
		if (!window)
			return;

		SDL_Event event;

		while (SDL_PollEvent(&event))
		{
			switch (event.type)
			{
			case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
				window->close = true;
				break;
			default:
				break;
			}
		}
	}

	bool should_close(Window window)
	{
		return window->close;
	}

	void* get_handle(Window window)
	{
		return window->handle;
	}

	bool get_size(Window window, int32_t* width, int32_t* height)
	{
		return SDL_GetWindowSizeInPixels(window->handle, width, height);
	}

} // namespace olivia::platform::window