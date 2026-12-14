#include "arena.hpp"
#include "memory.hpp"

#include <bit>
#include <memory>
#include <new>

namespace olivia
{
	struct ArenaBlock
	{
		ArenaBlock* next{};
		std::byte* data{};
	};

	struct MemoryArena_T
	{
		size_t block_size;
		ArenaBlock* first{};
		ArenaBlock* current{};
		size_t offset{};
	};
}

namespace olivia::arena
{
	Result create(MemoryArena& arena, size_t block_size)
	{
		if (arena || !block_size || block_size > PTRDIFF_MAX - sizeof(ArenaBlock))
			return Error;

		void* storage = memory::allocate(sizeof(MemoryArena_T));
		if (!storage)
			return Error;
		arena = new (storage) MemoryArena_T{block_size};
		return Success;
	}

	void destroy(MemoryArena& arena)
	{
		if (!arena)
			return;
		while (auto* block = arena->first)
		{
			arena->first = block->next;
			memory::deallocate(block);
		}
		memory::deallocate(arena);
		arena = nullptr;
	}

	void* allocate(MemoryArena arena, size_t size, size_t alignment)
	{
		if (!arena || !size || !std::has_single_bit(alignment) || size > arena->block_size)
			return nullptr;

		auto* block = arena->current;
		if (block)
		{
			size_t space = arena->block_size - arena->offset;
			void* ptr = block->data + arena->offset;
			if (std::align(alignment, size, ptr, space))
			{
				arena->offset = arena->block_size - space + size;
				return ptr;
			}
		}

		auto& next = block ? block->next : arena->first;
		size_t space = arena->block_size;
		void* ptr = next ? next->data : nullptr;
		if (!next || !std::align(alignment, size, ptr, space))
		{
			// Keep padding outside the usable block. Only replace an unused block.
			const size_t padding = alignment - 1;
			if (padding > PTRDIFF_MAX - sizeof(ArenaBlock) - arena->block_size)
				return nullptr;
			space = arena->block_size + padding;
			void* storage = memory::allocate(sizeof(ArenaBlock) + space);
			if (!storage)
				return nullptr;
			auto* fresh = new (storage) ArenaBlock{};
			ptr = fresh + 1;
			std::align(alignment, arena->block_size, ptr, space);
			fresh->data = static_cast<std::byte*>(ptr);
			fresh->next = next ? next->next : nullptr;
			memory::deallocate(next);
			next = fresh;
			space = arena->block_size;
		}
		arena->current = next;
		arena->offset = arena->block_size - space + size;
		return ptr;
	}

	void reset(MemoryArena arena)
	{
		if (arena)
		{
			arena->current = nullptr;
			arena->offset = 0;
		}
	}
} // namespace olivia::arena
