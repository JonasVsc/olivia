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

} // namespace olivia::gpu

namespace olivia::gpu::instance
{
	Result create(Instance* instance);

	void destroy(Instance instance);

	void* get_handle(Instance instance);

} // namespace olivia::gpu::instance