#include "camera.hpp"
#include "context.hpp"

namespace olivia::graphics
{
	Camera& camera()
	{
		return g_context.camera;
	}

} // namespace olivia::graphics
