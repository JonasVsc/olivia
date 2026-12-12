#include "time.hpp"

#include <SDL3/SDL_timer.h>

namespace olivia::time
{
	uint64_t now_ns()
	{
		return SDL_GetTicksNS();
	}

	void sleep_ns(uint64_t ns)
	{
		SDL_DelayNS(ns);
	}

} // namespace olivia::time