#include "platform.hpp"
#include "types.hpp"

#include <SDL3/SDL_init.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_video.h>
#include <SDL3/SDL_vulkan.h>

#include <scope_guard.hpp>

namespace olivia
{
	struct Window_T
	{
		SDL_Window* handle = nullptr;
		bool close = false;
	};

	struct Platform_T
	{
		Window main_window{};
	};

} // namespace olivia

namespace olivia::platform
{
	Result init(Platform* platform)
	{
		if (!platform)
			return Error;

		auto plat = static_cast<Platform>(calloc(1, sizeof(*platform)));

		if (!plat)
			return Error;

		auto sg_plat = sg::make_scope_guard([plat]() noexcept { free(plat); });

#ifdef linux
		if (!SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "x11"))
			return Error;
#endif

		if (!SDL_Init(SDL_INIT_VIDEO))
			return Error;

		*platform = plat;

		sg_plat.dismiss();
		return Success;
	}

	void quit(Platform platform)
	{
		SDL_Quit();
	}

	void poll_events(Platform platform)
	{
		SDL_Event event;

		while (SDL_PollEvent(&event))
		{
			switch (event.type)
			{
			case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
				if (platform->main_window)
					platform->main_window->close = true;
				break;
			default:
				break;
			}
		}
	}

	Result create_window(Platform platform, const WindowCreateInfo& create_info, Window* window)
	{
		if (!platform || !window || create_info.width <= 0 || create_info.height <= 0 || !create_info.title)
			return Error;

		auto win = static_cast<Window>(calloc(1, sizeof(*window)));

		if (!win)
			return Error;

		auto sg_win = sg::make_scope_guard([win]() { free(win); });

		SDL_Window* win_handle = SDL_CreateWindow(create_info.title, create_info.width, create_info.height, SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE);

		if (!win_handle)
			return Error;

		win->handle = win_handle;
		win->close = false;

		*window = win;
		platform->main_window = win;

		sg_win.dismiss();
		return Success;
	}

	void destroy_window(Platform platform, Window window)
	{
		if (!window)
			return;

		SDL_DestroyWindow(window->handle);
	}

	bool platform::window_should_close(Window window)
	{
		return window->close;
	}

	void* platform::window_get_handle(Window window)
	{
		return window->handle;
	}

} // namespace olivia::platform