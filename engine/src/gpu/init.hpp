#pragma once

#include <olivia/result.hpp>

namespace olivia::gpu
{
	Result init();

	void destroy();

	void wait();

} // namespace olivia::gpu
