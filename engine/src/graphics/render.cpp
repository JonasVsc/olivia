#include "render.hpp"

#include "core/guard.hpp"
#include "gpu/frame.hpp"

namespace olivia::graphics
{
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

} // namespace olivia::graphics
