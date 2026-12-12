#include "olivia.hpp"

int main()
{
	guard(olivia::platform::init("olivia", 800, 600));
	defer(olivia::platform::destroy());

	guard(olivia::gpu::init());
	defer(olivia::gpu::destroy());

	guard(olivia::graphics::init());
	defer(olivia::graphics::destroy());


	for (;;)
	{
		olivia::platform::poll_events();

		if (olivia::platform::should_quit())
			break;

		if (olivia::platform::is_minimized())
		{
			olivia::platform::wait_event();
			continue;
		}

		guard(olivia::graphics::render());
	}

	return 0;
}