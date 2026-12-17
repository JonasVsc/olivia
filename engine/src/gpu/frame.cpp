#include "frame.hpp"
#include "internal.hpp"

#include "core/guard.hpp"
#include "core/log.hpp"

namespace olivia::gpu
{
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

		void transition_color_image(VkImageLayout from, VkImageLayout to, VkAccessFlags src, VkAccessFlags dst)
		{
			Context& ctx = g_context;
			const VkImageMemoryBarrier barrier = {
				.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
				.srcAccessMask = src,
				.dstAccessMask = dst,
				.oldLayout = from,
				.newLayout = to,
				.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
				.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
				.image = ctx.swapchain.images[ctx.image_index],
				.subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1}};

			constexpr auto stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
			vkCmdPipelineBarrier(ctx.frames[ctx.frame_index].commands, stage, stage, 0, 0, nullptr, 0, nullptr, 1, &barrier);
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

		transition_color_image(VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, 0, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
		return Success;
	}

	void clear_color(float red, float green, float blue, float alpha)
	{
		Context& ctx = g_context;
		const auto commands = ctx.frames[ctx.frame_index].commands;
		const VkRenderingAttachmentInfo color = {
			.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
			.imageView = ctx.swapchain.views[ctx.image_index],
			.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
			.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
			.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
			.clearValue = {.color = {.float32 = {red, green, blue, alpha}}}};
		const VkRenderingInfo rendering = {
			.sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
			.renderArea = {.extent = ctx.swapchain.extent},
			.layerCount = 1,
			.colorAttachmentCount = 1,
			.pColorAttachments = &color};

		vkCmdBeginRendering(commands, &rendering);
		vkCmdEndRendering(commands);
	}

	Result end_frame()
	{
		Context& ctx = g_context;

		transition_color_image(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, 0);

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
