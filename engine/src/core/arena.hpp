#pragma once

#include "types.hpp"

#include <cstddef>

namespace olivia
{
	struct MemoryArena_T;
	using MemoryArena = MemoryArena_T*;
}

namespace olivia::arena
{
	Result create(MemoryArena& arena, size_t block_size = 64 * 1024);
	void destroy(MemoryArena& arena);

	// A single allocation may use the full block size at any power-of-two alignment.
	void* allocate(MemoryArena arena, size_t size, size_t alignment = alignof(std::max_align_t));

	// Invalidates all allocations and retains blocks for reuse.
	void reset(MemoryArena arena);
} // namespace olivia::arena
