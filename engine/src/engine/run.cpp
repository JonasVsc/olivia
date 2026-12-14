#include "run.hpp"
#include "application.hpp"

#include "core/defer.hpp"
#include "core/guard.hpp"
#include "time/time.hpp"
#include "platform/platform.hpp"
#include "gpu/init.hpp"
#include "gpu/frame.hpp"
#include "graphics/graphics.hpp"

namespace olivia::engine
{
	Result run(const Application& app)
	{
		if (!app.init || !app.update || !app.shutdown)
			return Error;

		guard(olivia::platform::init("olivia", 800, 600));
		defer(olivia::platform::destroy());

		guard(olivia::gpu::init());
		defer(olivia::gpu::destroy());

		guard(olivia::graphics::init());
		defer(olivia::graphics::destroy());
		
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
				olivia::platform::wait_event();
				previous = time::now_ns();
				continue;
			}

			const auto now = time::now_ns();
			const double delta_seconds = static_cast<double>(now - previous) / 1e9;
			previous = now;

			app.update(app.user_data, delta_seconds);

			const auto begin = olivia::gpu::begin_frame();

			if (begin == olivia::SkipFrame)
			{
				olivia::graphics::discard_draws();
				continue;
			}

			guard(begin);

			olivia::graphics::update();
			guard(olivia::graphics::render());

			const auto end = olivia::gpu::end_frame();

			if (end == olivia::SkipFrame)
				continue;

			guard(end);
		}

		return Success;
	}

} // namespace olivia::engine
