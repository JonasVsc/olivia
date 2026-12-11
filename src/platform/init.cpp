#include "init.hpp"
#include "context.hpp"

#include "core/log.hpp"

#include <SDL3/SDL_init.h>

namespace olivia::platform
{
	Context g_context{};

	Result init(const char* title, int width, int height)
	{
		if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS))
			return Error;

		g_context.window = SDL_CreateWindow(title, width, height, SDL_WINDOW_VULKAN);

		if (!g_context.window)
			return Error;

		log(LogLevel::Trace, "Platform init");
		return Success;
	}

	bool should_quit()
	{
		return g_context.quit;
	}

	void destroy()
	{
		log(LogLevel::Trace, "Platform destroy");
		SDL_Quit();
	}

} // namespace olivia::platform