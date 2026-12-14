#pragma once

#include "handles.hpp"

#include "core/types.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace olivia::gpu
{
	enum class BufferUsage : uint8_t
	{
		TransferSource = 1 << 0,
		TransferDestination = 1 << 1,
		Vertex = 1 << 2,
		Index = 1 << 3,
		Uniform = 1 << 4,
		Storage = 1 << 5,
		Indirect = 1 << 6,
		DeviceAddress = 1 << 7
	};

	constexpr BufferUsage operator|(BufferUsage a, BufferUsage b)
	{
		return static_cast<BufferUsage>(static_cast<uint8_t>(a) | static_cast<uint8_t>(b));
	}

	enum class BufferMemory : uint8_t
	{
		Device,	 // GPU access only.
		Upload,	 // CPU writes via buffer::write.
		Readback // CPU reads via buffer::read.
	};

	struct BufferCreateInfo
	{
		uint64_t size = 0;
		BufferUsage usage{};
		BufferMemory memory = BufferMemory::Device;
	};

} // namespace olivia::gpu

namespace olivia::gpu::buffer
{
	// Pass a null handle. Transfer usages are explicit for all memory types.
	Result create(const BufferCreateInfo& info, Buffer& buffer);

	// Clears the handle immediately. The GPU releases the allocation after its last use.
	void destroy(Buffer& buffer);

	// Copies the source bytes now. Outside a frame or during rendering the transfer runs at the next begin_frame.
	Result upload(Buffer buffer, std::span<const std::byte> data, uint64_t offset = 0);

	// Offsets are in bytes. After a copy, retry once begin_frame observes its fence or wait() returns after submission.
	Result write(Buffer buffer, std::span<const std::byte> data, uint64_t offset = 0);

	// Fill the upload range sequentially. The span is valid only during the callback.
	using Writer = void (*)(std::span<std::byte> destination, const void* source);
	Result write_mapped(Buffer buffer, uint64_t offset, size_t size, Writer writer, const void* source);

	Result read(Buffer buffer, std::span<std::byte> data, uint64_t offset = 0);

	// Returns zero unless DeviceAddress was requested. Register shader access
	// with gpu::use_shader_buffer even when reusing a cached address.
	uint64_t device_address(Buffer buffer);

} // namespace olivia::gpu::buffer
