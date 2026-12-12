#include "render.hpp"

#include "core/log.hpp"
#include "core/guard.hpp"

#include "gpu/frame.hpp"


namespace olivia::graphics
{
	Result render()
	{
		guard(gpu::begin_frame());



		guard(gpu::end_frame());

		return Success;
	}
}