#include "depth.hpp"
#include "context.hpp"

#include "core/guard.hpp"

#include <vk_mem_alloc.h>

namespace olivia::gpu
{
	VkFormat depth_format()
	{
		VkFormatProperties properties;
		vkGetPhysicalDeviceFormatProperties(g_context.physical_device, VK_FORMAT_D32_SFLOAT, &properties);
		return (properties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) ? VK_FORMAT_D32_SFLOAT : VK_FORMAT_D16_UNORM;
	}

	namespace
	{
		Result create_depth()
		{
			Context& ctx = g_context;
			const auto extent = ctx.swapchain.extent;
			VkImageCreateInfo image_ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
										  .imageType = VK_IMAGE_TYPE_2D,
										  .format = depth_format(),
										  .extent = {extent.width, extent.height, 1},
										  .mipLevels = 1,
										  .arrayLayers = 1,
										  .samples = VK_SAMPLE_COUNT_1_BIT,
										  .tiling = VK_IMAGE_TILING_OPTIMAL,
										  .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT};

			VmaAllocationCreateInfo allocation_ci = {.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
			DepthTarget depth{};
			if (vmaCreateImage(ctx.allocator, &image_ci, &allocation_ci, &depth.image, &depth.allocation, nullptr) != VK_SUCCESS)
				return Error;

			VkImageViewCreateInfo view_ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
											 .image = depth.image,
											 .viewType = VK_IMAGE_VIEW_TYPE_2D,
											 .format = image_ci.format,
											 .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT, .levelCount = 1, .layerCount = 1}};
			if (vkCreateImageView(ctx.device, &view_ci, nullptr, &depth.view) != VK_SUCCESS)
			{
				vmaDestroyImage(ctx.allocator, depth.image, depth.allocation);
				return Error;
			}

			ctx.depth = depth;
			return Success;
		}
	} // namespace

	Result prepare_depth(VkCommandBuffer commands)
	{
		if (!g_context.depth.image)
			guard(create_depth());

		// The graphics queue shares one depth target. Order the next clear after previous tests and stores.
		constexpr VkPipelineStageFlags tests = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		VkImageMemoryBarrier barrier = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
										.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
										.dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
										.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
										.newLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
										.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
										.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
										.image = g_context.depth.image,
										.subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT, .levelCount = 1, .layerCount = 1}};
		vkCmdPipelineBarrier(commands, tests, tests, 0, 0, nullptr, 0, nullptr, 1, &barrier);
		return Success;
	}

	void destroy_depth()
	{
		Context& ctx = g_context;
		if (!ctx.depth.image)
			return;
		vkDestroyImageView(ctx.device, ctx.depth.view, nullptr);
		vmaDestroyImage(ctx.allocator, ctx.depth.image, ctx.depth.allocation);
		ctx.depth = {};
	}
} // namespace olivia::gpu
