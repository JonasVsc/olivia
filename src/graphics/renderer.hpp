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


} // namespace olivia::gpu

namespace olivia::graphics
{
	struct Renderer_T;
	using Renderer = Renderer_T*;

} // namespace olivia::graphics

namespace olivia::graphics::renderer
{
	Result create(platform::Window window, gpu::Device device, Renderer* renderer);

} // namespace olivia::graphics::renderer