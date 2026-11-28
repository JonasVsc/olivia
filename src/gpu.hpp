#pragma once

#include <cstdint>

namespace olivia
{
	enum Result : uint8_t;

	struct Window_T;
	using Window = Window_T*;

	struct GPU_T;
	using GPU = GPU_T*;

} // namespace olivia

namespace olivia::gpu
{
	Result init(GPU* gpu);

	void shutdown(GPU gpu);

	void* get_instance(GPU gpu);

} // namespace olivia::gpu