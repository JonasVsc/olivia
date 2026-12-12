#pragma once

#include "core/types.hpp"

namespace olivia::gpu
{
	Result init();

	void destroy();

	void wait();

} // namespace olivia::gpu