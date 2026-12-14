#pragma once

#include "core/types.hpp"

#include <volk.h>

VK_DEFINE_HANDLE(VmaAllocation)

namespace olivia::gpu
{
	struct DepthTarget
	{
		VkImage image;
		VkImageView view;
		VmaAllocation allocation;
	};

	VkFormat depth_format();

	Result prepare_depth(VkCommandBuffer commands);

	void destroy_depth();

} // namespace olivia::gpu
