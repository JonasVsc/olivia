#include "frame.hpp"
#include "context.hpp"

#include "core/log.hpp"

namespace olivia::gpu
{
	Result begin_frame()
	{
		Context& ctx = g_context;

		if (vkWaitForFences(ctx.device, 1, &ctx.frames[ctx.frame_index].in_flight_fence, VK_TRUE, UINT64_MAX) != VK_SUCCESS)
			return Error;

		auto acquire_res =
			vkAcquireNextImageKHR(ctx.device, ctx.swapchain.handle, UINT64_MAX, ctx.frames[ctx.frame_index].image_semaphore, VK_NULL_HANDLE, &ctx.image_index);

		if (vkResetFences(ctx.device, 1, &ctx.frames[ctx.frame_index].in_flight_fence) != VK_SUCCESS)
			return Error;

		if (vkResetCommandBuffer(ctx.frames[ctx.frame_index].commands, 0) != VK_SUCCESS)
			return Error;

		VkCommandBufferBeginInfo commands_info = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};

		vkBeginCommandBuffer(ctx.frames[ctx.frame_index].commands, &commands_info);

		return Success;
	}

	Result end_frame()
	{
		Context& ctx = g_context;

		VkImageMemoryBarrier barrier = {
			.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
			.srcAccessMask = 0,
			.dstAccessMask = 0,
			.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
			.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
			.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
			.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
			.image = ctx.swapchain.images[ctx.image_index],
			.subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = 1}};

		vkCmdPipelineBarrier(ctx.frames[ctx.frame_index].commands, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, NULL, 0, NULL,
							 1, &barrier);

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
			log(LogLevel::Error, "reacreate swapchain not implemented");
			// recreate_swapchain();
		}
		else if (result != VK_SUCCESS)
		{
			log(LogLevel::Fatal, "Failed to present swapchain image");
		}

		ctx.frame_index = (ctx.frame_index + 1) % MAX_FRAMES_IN_FLIGHT;

		return Success;
	}

} // namespace olivia::gpu
