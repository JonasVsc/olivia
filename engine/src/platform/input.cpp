#include "input.hpp"
#include "context.hpp"

#include "core/log.hpp"

#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_mouse.h>

namespace olivia::platform
{
	const Input& input()
	{
		return g_context.input;
	}

	Result set_relative_mouse(bool enabled)
	{
		Context& ctx = g_context;
		if (!ctx.window || (enabled && !ctx.accept_input))
			return Error;
		if (SDL_GetWindowRelativeMouseMode(ctx.window) == enabled)
			return Success;

		if (enabled)
			SDL_GetMouseState(&ctx.cursor_x, &ctx.cursor_y);
		else if (SDL_GetKeyboardFocus() == ctx.window)
			SDL_WarpMouseInWindow(ctx.window, ctx.cursor_x, ctx.cursor_y);

		if (!SDL_SetWindowRelativeMouseMode(ctx.window, enabled))
		{
			log(LogLevel::Error, "Failed to change relative mouse mode: {}", SDL_GetError());
			return Error;
		}

		// Motion collected before the mode change belongs to the previous mode.
		ctx.input.mouse_dx = 0;
		ctx.input.mouse_dy = 0;
		return Success;
	}

} // namespace olivia::platform
