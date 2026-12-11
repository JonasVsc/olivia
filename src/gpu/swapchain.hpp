#pragma once

#include "core/types.hpp"

namespace olivia::gpu
{
	struct Swapchain_T;
	using Swapchain = Swapchain_T*;

} // namespace olivia::gpu

namespace olivia::gpu::swapchain
{
	Result create(Swapchain& swapchain);

	void destroy(Swapchain& swapchain);

} // namespace olivia::gpu::swapchain