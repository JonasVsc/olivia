#pragma once

#include <cstdint>

namespace olivia
{
	enum Result : uint8_t;

} // namespace olivia

namespace olivia::gpu
{
	struct Instance_T;
	using Instance = Instance_T*;

	struct Surface_T;
	using Surface = Surface_T*;

	struct Device_T;
	using Device = Device_T*;

} // namespace olivia::gpu

namespace olivia::gpu::device
{
	Result create(Instance instance, Surface surface, Device* device);

	void destroy(Device device);

	void* get_handle(Device device);

	void* get_physical_handle(Device device);

} // namespace olivia::gpu::device