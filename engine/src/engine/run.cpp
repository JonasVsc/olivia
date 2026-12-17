#include "run.hpp"

#include "core/defer.hpp"
#include "core/guard.hpp"
#include "gpu/init.hpp"
#include "graphics/init.hpp"
#include "graphics/render.hpp"
#include "platform/platform.hpp"
#include "time/time.hpp"

namespace olivia::engine
{
	Result run(const Application& app)
	{
		if (!app.init || !app.update || !app.shutdown)
			return Error;

		guard(olivia::platform::init("olivia", 800, 600));
		defer(olivia::platform::destroy());

		guard(gpu::init());
		defer(gpu::destroy());

		guard(graphics::init());
		defer(graphics::destroy());

		guard(app.init(app.user_data));
		defer(gpu::wait(), app.shutdown(app.user_data));

		auto previous = time::now_ns();

		for (;;)
		{
			olivia::platform::poll_events();

			if (olivia::platform::should_quit())
				break;

			if (olivia::platform::is_minimized())
			{
				guard(olivia::platform::wait_event());
				previous = time::now_ns();
				continue;
			}

			const auto now = time::now_ns();
			const double delta_seconds = static_cast<double>(now - previous) / 1e9;
			previous = now;

			app.update(app.user_data, delta_seconds);

			guard(graphics::render());
		}

		return Success;
	}

} // namespace olivia::engine
