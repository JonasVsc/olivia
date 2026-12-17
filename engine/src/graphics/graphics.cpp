#include "graphics.hpp"

#include "core/guard.hpp"
#include "gpu/frame.hpp"
#include "gpu/init.hpp"

namespace olivia::graphics
{
	Result init()
	{
		return gpu::init();
	}

	Result render()
	{
		const auto begin = gpu::begin_frame();
		if (begin == SkipFrame)
			return Success;
		guard(begin);

		gpu::clear_color(0.0f, 0.0f, 0.0f, 1.0f);

		const auto end = gpu::end_frame();
		return end == SkipFrame ? Success : end;
	}

	void wait()
	{
		gpu::wait();
	}

	void destroy()
	{
		gpu::destroy();
	}

} // namespace olivia::graphics
