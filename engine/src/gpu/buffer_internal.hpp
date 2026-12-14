#pragma once

#include "buffer.hpp"

#include <cstddef>
#include <cstdint>
#include <volk.h>

VK_DEFINE_HANDLE(VmaAllocation)

namespace olivia::gpu
{
	struct Buffer_T
	{
		VkBuffer handle;
		VmaAllocation allocation;
		VkDeviceSize size;
		VkBufferUsageFlags usage;
		BufferMemory memory;
		std::byte* mapped;
		VkDeviceAddress address;
		uint64_t last_use;
		uint64_t protected_bytes;

		Buffer prev;
		Buffer next;
	};

	inline bool valid_buffer_range(Buffer buffer, uint64_t offset, uint64_t size)
	{
		return buffer && size && offset <= buffer->size && size <= buffer->size - offset;
	}

} // namespace olivia::gpu
