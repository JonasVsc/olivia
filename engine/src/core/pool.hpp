#pragma once

#include "types.hpp"

#include <cstddef>

namespace olivia
{
	struct MemoryPool_T;
	using MemoryPool = MemoryPool_T*;

} // namespace olivia

namespace olivia::pool
{
	// Pass a null handle. The block size includes allocation headers and padding.
	Result create(MemoryPool& pool, size_t block_size = 64 * 1024);

	void destroy(MemoryPool& pool);

	// Alignment must be a power of two. Returns nullptr on failure.
	void* allocate(MemoryPool pool, size_t size, size_t alignment = alignof(std::max_align_t));

	// Only the last release in a block makes its storage reusable.
	void deallocate(void* ptr);

} // namespace olivia::pool
