#include "run.hpp"
#include "context.hpp"

#include "core/core.hpp"
#include "platform/platform.hpp"
#include "gpu/gpu.hpp"
#include "graphics/graphics.hpp"

namespace olivia::engine
{
	Result run()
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

			const auto begin = olivia::gpu::begin_frame();

			if (begin == olivia::SkipFrame)
				continue;

			guard(begin);

			const auto end = olivia::gpu::end_frame();

			if (end == olivia::SkipFrame)
				continue;

			guard(end);
		}

		return Success;
	}

} // namespace olivia::engine