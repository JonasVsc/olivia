#include "platform.hpp"

#include "core/log.hpp"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_video.h>

namespace olivia::platform
{
	namespace
	{
		struct Context
		{
			SDL_Window* window = nullptr;
			bool quit = false;
		};

		Context g_context;
	}

	Result init(const char* title, int width, int height)
	{
		if (g_context.window || !SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS))
			return Error;

		g_context.window = SDL_CreateWindow(title, width, height, SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE);
		if (!g_context.window)
		{
			SDL_Quit();
			return Error;
		}

		log(LogLevel::Trace, "Platform init");
		return Success;
	}

	void destroy()
	{
		if (!g_context.window)
			return;

		SDL_DestroyWindow(g_context.window);
		SDL_Quit();
		g_context = {};
		log(LogLevel::Trace, "Platform destroy");
	}

	void poll_events()
	{
		SDL_Event event;
		while (SDL_PollEvent(&event))
		{
			if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
			{
				log(LogLevel::Trace, "Event: Window close requested");
				g_context.quit = true;
			}
		}
	}

	Result wait_event()
	{
		return SDL_WaitEvent(nullptr) ? Success : Error;
	}

	bool should_quit()
	{
		return g_context.quit;
	}

	bool is_minimized()
	{
		return (SDL_GetWindowFlags(g_context.window) & SDL_WINDOW_MINIMIZED) != 0;
	}

	bool get_size(int& width, int& height)
	{
		return SDL_GetWindowSizeInPixels(g_context.window, &width, &height);
	}

	SDL_Window* get_window()
	{
		return g_context.window;
	}

} // namespace olivia::platform
