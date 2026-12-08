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
	struct Surface_T;
	using Surface = Surface_T*;

	struct Device_T;
	using Device = Device_T*;

	struct Swapchain_T;
	using Swapchain = Swapchain_T*;

} // namespace olivia::gpu

namespace olivia::graphics
{
	struct Renderer_T;
	using Renderer = Renderer_T*;

	struct RendererCreateInfo
	{
		platform::Window window;
		gpu::Surface surface;
		bool vsync;
	};

} // namespace olivia::graphics

namespace olivia::graphics::renderer
{
	Result create(gpu::Device device, const RendererCreateInfo& create_info, Renderer* renderer);

	void destroy(Renderer renderer);

} // namespace olivia::graphics::renderer
