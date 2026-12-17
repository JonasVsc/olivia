#include "init.hpp"

#include "gpu/init.hpp"

namespace olivia::graphics
{
	Result init()
	{
		return gpu::init();
	}

	void destroy()
	{
		gpu::destroy();
	}

	void wait()
	{
		gpu::wait();
	}

} // namespace olivia::graphics
