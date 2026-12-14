#include "frame.hpp"
#include "context.hpp"
#include "swapchain.hpp"

#include "core/guard.hpp"
#include "core/log.hpp"

#include <cstdint>

namespace olivia::gpu
{
	float frame_aspect_ratio()
	{
		const auto extent = g_context.swapchain.extent;
		return static_cast<float>(extent.width) / static_cast<float>(extent.height);
	}

	namespace
	{
		Result acquire_next_image()
		{
			Context& ctx = g_context;
			if (ctx.swapchain_dirty)
				guard(recreate_swapchain());

			const auto result = vkAcquireNextImageKHR(ctx.device, ctx.swapchain.handle, UINT64_MAX, ctx.frames[ctx.frame_index].image_semaphore, VK_NULL_HANDLE,
													  &ctx.image_index);
			if (result == VK_ERROR_OUT_OF_DATE_KHR)
			{
				ctx.swapchain_dirty = true;
				return SkipFrame;
			}

			// A suboptimal acquisition still signals the semaphore. Submit this frame before rebuilding.
			if (result == VK_SUBOPTIMAL_KHR)
				ctx.swapchain_dirty = true;
			else if (result != VK_SUCCESS)
				return Error;

			return Success;
		}

		VkImageMemoryBarrier swapchain_barrier(VkImageLayout old_layout, VkImageLayout new_layout)
		{
			Context& ctx = g_context;
			return VkImageMemoryBarrier{.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
										.oldLayout = old_layout,
										.newLayout = new_layout,
										.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
										.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
										.image = ctx.swapchain.images[ctx.image_index],
										.subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1}};
		}

	} // namespace

	Result begin_frame()
	{
		Context& ctx = g_context;

		if (vkWaitForFences(ctx.device, 1, &ctx.frames[ctx.frame_index].in_flight_fence, VK_TRUE, UINT64_MAX) != VK_SUCCESS)
			return Error;

		const auto acquire_res = acquire_next_image();
		if (acquire_res != Success)
			return acquire_res;

		if (vkResetFences(ctx.device, 1, &ctx.frames[ctx.frame_index].in_flight_fence) != VK_SUCCESS)
			return Error;

		if (vkResetCommandBuffer(ctx.frames[ctx.frame_index].commands, 0) != VK_SUCCESS)
			return Error;

		VkCommandBufferBeginInfo commands_info = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};

		if (vkBeginCommandBuffer(ctx.frames[ctx.frame_index].commands, &commands_info) != VK_SUCCESS)
			return Error;

		VkImageMemoryBarrier barrier = swapchain_barrier(VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		barrier.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

		vkCmdPipelineBarrier(ctx.frames[ctx.frame_index].commands, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
							 0, 0, nullptr, 0, nullptr, 1, &barrier);

		return Success;
	}

	Result end_frame()
	{
		Context& ctx = g_context;

		VkImageMemoryBarrier barrier = swapchain_barrier(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
		barrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

		vkCmdPipelineBarrier(ctx.frames[ctx.frame_index].commands, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0,
							 nullptr, 0, nullptr, 1, &barrier);

		if (vkEndCommandBuffer(ctx.frames[ctx.frame_index].commands) != VK_SUCCESS)
			return Error;

		VkSubmitInfo submit_info = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO};

		VkSemaphore wait_semaphores[] = {ctx.frames[ctx.frame_index].image_semaphore};
		VkPipelineStageFlags wait_stages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};

		submit_info.waitSemaphoreCount = 1;
		submit_info.pWaitSemaphores = wait_semaphores;
		submit_info.pWaitDstStageMask = wait_stages;

		submit_info.commandBufferCount = 1;
		submit_info.pCommandBuffers = &ctx.frames[ctx.frame_index].commands;

		VkSemaphore signal_semaphores[] = {ctx.swapchain.semaphores[ctx.image_index]};
		submit_info.signalSemaphoreCount = 1;
		submit_info.pSignalSemaphores = signal_semaphores;

		if (vkQueueSubmit(ctx.graphics_queue, 1, &submit_info, ctx.frames[ctx.frame_index].in_flight_fence) != VK_SUCCESS)
			return Error;

		VkPresentInfoKHR present_info = {.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
										 .pNext = NULL,
										 .waitSemaphoreCount = 1,
										 .pWaitSemaphores = signal_semaphores,
										 .swapchainCount = 1,
										 .pSwapchains = &ctx.swapchain.handle,
										 .pImageIndices = &ctx.image_index,
										 .pResults = NULL};

		VkResult result = vkQueuePresentKHR(ctx.graphics_queue, &present_info);

		if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR)
		{
			ctx.swapchain_dirty = true;
		}
		else if (result != VK_SUCCESS)
		{
			log(LogLevel::Fatal, "Failed to present swapchain image");
			return Error;
		}

		ctx.frame_index = (ctx.frame_index + 1) % MAX_FRAMES_IN_FLIGHT;

		return ctx.swapchain_dirty ? SkipFrame : Success;
	}

} // namespace olivia::gpu
