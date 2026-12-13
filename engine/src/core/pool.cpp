#include "pool.hpp"

#include "memory.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <memory>
#include <new>

namespace olivia
{
	struct MemoryBlock
	{
		MemoryPool pool;
		
		std::byte* data;
		size_t offset = 0;
		size_t refs = 0;

		MemoryBlock* prev = nullptr;
		MemoryBlock* next = nullptr;
	};

	struct MemoryPool_T
	{
		size_t block_size;

		MemoryBlock* active_blocks = nullptr;
		MemoryBlock* free_blocks = nullptr;
	};

} // namespace olivia

namespace olivia::pool
{
	namespace
	{
		struct AllocationHeader
		{
			MemoryBlock* block;
		};

		void push_block(MemoryBlock*& head, MemoryBlock* block)
		{
			block->prev = nullptr;
			block->next = head;
			if (head)
				head->prev = block;
			head = block;
		}

		void remove_block(MemoryBlock*& head, MemoryBlock* block)
		{
			if (block->prev)
				block->prev->next = block->next;
			else
				head = block->next;

			if (block->next)
				block->next->prev = block->prev;
		}

		void destroy_blocks(MemoryBlock* block)
		{
			while (block)
			{
				auto next = block->next;
				memory::deallocate(block);
				block = next;
			}
		}

		// Zero denotes no fit. Probing a block never advances its offset.
		size_t allocation_end(const MemoryBlock* block, size_t size, size_t alignment)
		{
			size_t available = block->pool->block_size - block->offset;
			
			if (available < sizeof(AllocationHeader))
				return 0;

			available -= sizeof(AllocationHeader);
			
			void* ptr = block->data + block->offset + sizeof(AllocationHeader);

			if (!std::align(alignment, size, ptr, available))
				return 0;

			return static_cast<std::byte*>(ptr) - block->data + size;
		}

		MemoryBlock* acquire_block(MemoryPool pool, size_t size, size_t alignment, size_t& end)
		{
			// Over-aligned requests may need different padding even in empty blocks.
			for (auto block = pool->free_blocks; block; block = block->next)
			{
				end = allocation_end(block, size, alignment);
				if (end)
				{
					remove_block(pool->free_blocks, block);
					return block;
				}
			}

			auto storage = static_cast<std::byte*>(memory::allocate(sizeof(MemoryBlock) + pool->block_size));
			if (!storage)
				return nullptr;

			auto block = new (storage) MemoryBlock{pool, storage + sizeof(MemoryBlock)};
			end = allocation_end(block, size, alignment);
			if (!end)
			{
				memory::deallocate(block);
				return nullptr;
			}
			return block;
		}

	} // namespace

	Result create(MemoryPool& pool, size_t block_size)
	{
		if (pool || block_size <= sizeof(AllocationHeader) || block_size > PTRDIFF_MAX - sizeof(MemoryBlock))
			return Error;

		void* storage = memory::allocate(sizeof(MemoryPool_T));
		if (!storage)
			return Error;

		pool = new (storage) MemoryPool_T{block_size};
		return Success;
	}

	void destroy(MemoryPool& pool)
	{
		if (!pool)
			return;

		destroy_blocks(pool->active_blocks);
		destroy_blocks(pool->free_blocks);
		memory::deallocate(pool);
		pool = nullptr;
	}

	void* allocate(MemoryPool pool, size_t size, size_t alignment)
	{
		if (!pool || !size || size > pool->block_size - sizeof(AllocationHeader) || !std::has_single_bit(alignment))
			return nullptr;

		alignment = std::max(alignment, alignof(AllocationHeader));
		MemoryBlock* best = nullptr;
		size_t end = 0;

		// All blocks have equal capacity, so the largest end offset leaves the least space.
		for (auto block = pool->active_blocks; block; block = block->next)
		{
			const size_t candidate = allocation_end(block, size, alignment);
			if (candidate > end)
			{
				best = block;
				end = candidate;
				if (end == pool->block_size)
					break;
			}
		}

		if (!best)
		{
			best = acquire_block(pool, size, alignment, end);
			if (!best)
				return nullptr;

			push_block(pool->active_blocks, best);
		}

		auto ptr = best->data + (end - size);
		new (ptr - sizeof(AllocationHeader)) AllocationHeader{best};
		best->offset = end;
		++best->refs;
		return ptr;
	}

	void deallocate(void* ptr)
	{
		if (!ptr)
			return;

		auto header = reinterpret_cast<AllocationHeader*>(static_cast<std::byte*>(ptr) - sizeof(AllocationHeader));
		
		auto block = header->block;

		if (--block->refs == 0)
		{
			block->offset = 0;
			remove_block(block->pool->active_blocks, block);
			push_block(block->pool->free_blocks, block);
		}
	}

} // namespace olivia::pool
