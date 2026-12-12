#pragma once

#include <cstdint>

namespace olivia::time
{
	uint64_t now_ns();

	void sleep_ns(uint64_t ns);

} // namespace olivia::time