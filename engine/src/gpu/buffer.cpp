#include "buffer.hpp"
#include "buffer_internal.hpp"
#include "context.hpp"

#include "core/defer.hpp"
#include "core/pool.hpp"

#include <cstring>
#include <new>
#include <vk_mem_alloc.h>

namespace olivia::gpu
{
	namespace
	{
		VkBufferUsageFlags buffer_usage(BufferUsage usage)
		{
			const auto has = [usage](BufferUsage bit) { return static_cast<uint8_t>(usage) & static_cast<uint8_t>(bit); };
			VkBufferUsageFlags flags = 0;
			if (has(BufferUsage::TransferSource))
				flags |= VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
			if (has(BufferUsage::TransferDestination))
				flags |= VK_BUFFER_USAGE_TRANSFER_DST_BIT;
			if (has(BufferUsage::Vertex))
				flags |= VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
			if (has(BufferUsage::Index))
				flags |= VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
			if (has(BufferUsage::Uniform))
				flags |= VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
			if (has(BufferUsage::Storage))
				flags |= VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
			if (has(BufferUsage::Indirect))
				flags |= VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT;
			if (has(BufferUsage::DeviceAddress))
				flags |= VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
			return flags;
		}

		void release_buffer(Buffer buffer)
		{
			vmaDestroyBuffer(g_context.allocator, buffer->handle, buffer->allocation);
			pool::deallocate(buffer);
		}

		void release_buffers(Buffer& head, uint64_t completed_serial)
		{
			Buffer* link = &head;
			while (*link)
			{
				Buffer buffer = *link;
				if (buffer->last_use > completed_serial)
				{
					link = &buffer->next;
					continue;
				}

				*link = buffer->next;
				release_buffer(buffer);
			}
		}

	} // namespace

	void collect_buffers()
	{
		release_buffers(g_context.retired_buffers, g_context.completed_serial);
	}

	void destroy_buffers()
	{
		release_buffers(g_context.buffers, UINT64_MAX);
		release_buffers(g_context.retired_buffers, UINT64_MAX);
	}

} // namespace olivia::gpu

namespace olivia::gpu::buffer
{
	Result create(const BufferCreateInfo& info, Buffer& buffer)
	{
		Context& ctx = g_context;
		if (buffer || !ctx.allocator || !ctx.buffer_pool || !info.size || info.size > ctx.max_buffer_size || info.usage == BufferUsage{})
			return Error;

		VkBufferCreateInfo buffer_ci = {
			.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = info.size, .usage = buffer_usage(info.usage), .sharingMode = VK_SHARING_MODE_EXCLUSIVE};

		VmaAllocationCreateInfo allocation_ci = {.usage = VMA_MEMORY_USAGE_AUTO};
		switch (info.memory)
		{
		case BufferMemory::Device:
			allocation_ci.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
			break;
		case BufferMemory::Upload:
			allocation_ci.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
			break;
		case BufferMemory::Readback:
			allocation_ci.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
			break;
		default:
			return Error;
		}

		void* storage = pool::allocate(ctx.buffer_pool, sizeof(Buffer_T), alignof(Buffer_T));
		if (!storage)
			return Error;
		defer_named(free_storage, pool::deallocate(storage));

		VkBuffer handle;
		VmaAllocation allocation;
		VmaAllocationInfo allocation_info;
		if (vmaCreateBuffer(ctx.allocator, &buffer_ci, &allocation_ci, &handle, &allocation, &allocation_info) != VK_SUCCESS)
			return Error;

		VkDeviceAddress address = 0;
		if (buffer_ci.usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT)
		{
			VkBufferDeviceAddressInfo address_info = {.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, .buffer = handle};
			address = vkGetBufferDeviceAddress(ctx.device, &address_info);
		}

		buffer = new (storage) Buffer_T{.handle = handle,
										.allocation = allocation,
										.size = info.size,
										.usage = buffer_ci.usage,
										.memory = info.memory,
										.mapped = static_cast<std::byte*>(allocation_info.pMappedData),
										.address = address,
										.next = ctx.buffers};
		if (ctx.buffers)
			ctx.buffers->prev = buffer;
		ctx.buffers = buffer;
		free_storage.dismiss();
		return Success;
	}

	void destroy(Buffer& buffer)
	{
		if (!buffer)
			return;

		Context& ctx = g_context;
		if (buffer->prev)
			buffer->prev->next = buffer->next;
		else
			ctx.buffers = buffer->next;
		if (buffer->next)
			buffer->next->prev = buffer->prev;

		// A shader may reference a device address without an explicit buffer command.
		if (buffer->address)
			buffer->last_use = ctx.submitted_serial + ctx.recording;

		if (buffer->last_use > ctx.completed_serial)
		{
			buffer->next = ctx.retired_buffers;
			ctx.retired_buffers = buffer;
		}
		else
			release_buffer(buffer);

		buffer = nullptr;
	}

	Result write(Buffer buffer, std::span<const std::byte> data, uint64_t offset)
	{
		if (!valid_buffer_range(buffer, offset, data.size()) || buffer->memory != BufferMemory::Upload || buffer->last_use > g_context.completed_serial)
			return Error;

		std::memcpy(buffer->mapped + offset, data.data(), data.size());
		return vmaFlushAllocation(g_context.allocator, buffer->allocation, offset, data.size()) == VK_SUCCESS ? Success : Error;
	}

	Result read(Buffer buffer, std::span<std::byte> data, uint64_t offset)
	{
		if (!valid_buffer_range(buffer, offset, data.size()) || buffer->memory != BufferMemory::Readback || buffer->last_use > g_context.completed_serial)
			return Error;

		if (vmaInvalidateAllocation(g_context.allocator, buffer->allocation, offset, data.size()) != VK_SUCCESS)
			return Error;

		std::memcpy(data.data(), buffer->mapped + offset, data.size());
		return Success;
	}

	uint64_t device_address(Buffer buffer)
	{
		return buffer ? buffer->address : 0;
	}

} // namespace olivia::gpu::buffer
