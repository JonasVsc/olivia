#include "events.hpp"
#include "context.hpp"

#include "core/log.hpp"

#include <SDL3/SDL_events.h>

namespace olivia::platform
{
	namespace
	{
		void process_input(Input& input, const SDL_Event& event)
		{
			switch (event.type)
			{
			case SDL_EVENT_KEY_DOWN:
			case SDL_EVENT_KEY_UP:
				if (event.key.scancode >= SDL_SCANCODE_A && event.key.scancode <= SDL_SCANCODE_Z)
					input.keys[event.key.scancode - SDL_SCANCODE_A] = event.type == SDL_EVENT_KEY_DOWN;
				break;

			case SDL_EVENT_MOUSE_BUTTON_DOWN:
			case SDL_EVENT_MOUSE_BUTTON_UP:
				if (event.button.button == SDL_BUTTON_LEFT)
					input.mouse_left = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
				else if (event.button.button == SDL_BUTTON_MIDDLE)
					input.mouse_middle = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
				else if (event.button.button == SDL_BUTTON_RIGHT)
					input.mouse_right = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
				break;

			case SDL_EVENT_MOUSE_MOTION:
				input.mouse_dx += event.motion.xrel;
				input.mouse_dy += event.motion.yrel;
				break;

			case SDL_EVENT_MOUSE_WHEEL:
				input.scroll_y += event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -event.wheel.y : event.wheel.y;
				break;
			}
		}

	} // namespace

	void poll_events()
	{
		Context& ctx = g_context;
		ctx.input.mouse_dx = 0;
		ctx.input.mouse_dy = 0;
		ctx.input.scroll_y = 0;

		SDL_Event event;
		while (SDL_PollEvent(&event))
		{
			switch (event.type)
			{
			case SDL_EVENT_QUIT:
			case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
				log(LogLevel::Trace, "Event: Window close requested");
				ctx.quit = true;
				break;

			case SDL_EVENT_WINDOW_FOCUS_LOST:
			case SDL_EVENT_WINDOW_MINIMIZED:
				ctx.input = {};
				ctx.accept_input = false;
				set_relative_mouse(false);
				break;

			case SDL_EVENT_WINDOW_FOCUS_GAINED:
				ctx.accept_input = true;
				break;

			default:
				if (ctx.accept_input)
					process_input(ctx.input, event);
				break;
			}
		}
	}

	void wait_event()
	{
		SDL_WaitEvent(nullptr);
	}

} // namespace olivia::platform
