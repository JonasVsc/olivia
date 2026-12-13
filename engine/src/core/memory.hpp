#pragma once

#include <cstddef>

namespace olivia::memory
{
	void* allocate(size_t size);

	void deallocate(void* ptr);

} // namespace olivia::memory
