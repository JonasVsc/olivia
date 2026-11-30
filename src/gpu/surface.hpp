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

	struct Instance_T;
	using Instance = Instance_T*;

} // namespace olivia::gpu

namespace olivia::gpu::surface
{
	Result create(platform::Window window, Instance instance, Surface* surface);

	void destroy(Surface surface);

	void* get_handle(Surface surface);

} // namespace olivia::gpu::surface