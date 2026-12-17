#pragma once

#include <olivia/result.hpp>

namespace olivia::graphics
{
	Result init();
	Result render();
	void wait();
	void destroy();

} // namespace olivia::graphics
