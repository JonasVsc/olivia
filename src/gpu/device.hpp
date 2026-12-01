#pragma once

#include <cstdint>

namespace olivia
{
	enum Result : uint8_t;

} // namespace olivia

namespace olivia::platform
{
	struct Window_T;
	using Window = Window_T*;

} // namespace olivia::platform

namespace olivia::gpu
{
	struct Instance_T;
	using Instance = Instance_T*;

	struct Surface_T;
	using Surface = Surface_T*;

	struct DeviceCreateInfo
	{
		bool check_presentation;
		platform::Window window;
	};

	struct Device_T;
	using Device = Device_T*;

} // namespace olivia::gpu

namespace olivia::gpu::device
{
	Result create(Instance instance, const DeviceCreateInfo& create_info, Device* device);

	void destroy(Device device);

} // namespace olivia::gpu::device