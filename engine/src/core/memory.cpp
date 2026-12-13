#include "memory.hpp"

#include <cstdlib>

namespace olivia::memory
{
	void* allocate(size_t size)
	{
		return std::malloc(size);
	}

	void deallocate(void* ptr)
	{
		std::free(ptr);
	}

} // namespace olivia::memory
