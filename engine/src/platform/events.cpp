#include "events.hpp"
#include "context.hpp"

#include "core/log.hpp"

#include <SDL3/SDL_events.h>

namespace olivia::platform
{
	void poll_events()
	{
		SDL_Event event;
		while (SDL_PollEvent(&event))
		{
			switch (event.type)
			{
			case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
				log(LogLevel::Trace, "Event: Window close requested");
				g_context.quit = true;
				break;
			}
		}
	}

	void wait_event()
	{
		SDL_WaitEvent(nullptr);
	}

} // namespace olivia::platform