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
	struct Device_T;
	using Device = Device_T*;

	struct Surface_T;
	using Surface = Surface_T*;

	struct Swapchain_T;
	using Swapchain = Swapchain_T*;

	struct SwapchainCreateInfo
	{
		platform::Window window;
		Surface surface;
		bool vsync;
	};

} // namespace olivia::gpu

namespace olivia::gpu::swapchain
{
	Result create(Device device, const SwapchainCreateInfo& create_info, Swapchain* swapchain);

	void destroy(Swapchain swapchain);

} // namespace olivia::gpu::swapchain