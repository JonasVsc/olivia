#include "init.hpp"
#include "context.hpp"

#include "core/log.hpp"

namespace olivia::graphics
{
	Context g_context;

	Result init()
	{
		gpu::swapchain::create(g_context.swapchain);

		log(LogLevel::Trace, "Graphics init");
		return Success;
	}

	void destroy()
	{
		gpu::swapchain::destroy(g_context.swapchain);
		log(LogLevel::Trace, "Graphics destroy");
	}

} // namespace olivia::graphics