#include "frame.hpp"
#include "context.hpp"
#include "swapchain.hpp"

#include "core/guard.hpp"
#include "core/log.hpp"

#include <algorithm>
#include <cstdint>

namespace olivia::gpu
{
	uint32_t frame_index()
	{
		return g_context.frame_index;
	}

	uint64_t frame_serial()
	{
		return g_context.recording ? g_context.submitted_serial + 1 : 0;
	}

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
		if (!ctx.device || ctx.recording)
			return Error;

		Frame& frame = ctx.frames[ctx.frame_index];
		if (vkWaitForFences(ctx.device, 1, &frame.in_flight_fence, VK_TRUE, UINT64_MAX) != VK_SUCCESS)
			return Error;

		ctx.completed_serial = std::max(ctx.completed_serial, frame.serial);
		collect_buffers();

		const auto acquire_res = acquire_next_image();
		if (acquire_res != Success)
			return acquire_res;

		if (vkResetFences(ctx.device, 1, &frame.in_flight_fence) != VK_SUCCESS)
			return Error;

		if (vkResetCommandBuffer(frame.commands, 0) != VK_SUCCESS)
			return Error;

		VkCommandBufferBeginInfo commands_info = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};

		if (vkBeginCommandBuffer(frame.commands, &commands_info) != VK_SUCCESS)
			return Error;

		VkImageMemoryBarrier barrier = swapchain_barrier(VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		barrier.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

		vkCmdPipelineBarrier(frame.commands, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0, 0, nullptr, 0,
							 nullptr, 1, &barrier);

		ctx.recording = true;
		ctx.color_written = false;
		return flush_uploads();
	}

	Result end_frame()
	{
		Context& ctx = g_context;
		if (!ctx.recording || ctx.rendering)
			return Error;

		Frame& frame = ctx.frames[ctx.frame_index];
		VkImageMemoryBarrier barrier = swapchain_barrier(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
		barrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

		vkCmdPipelineBarrier(frame.commands, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, 1,
							 &barrier);

		if (vkEndCommandBuffer(frame.commands) != VK_SUCCESS)
			return Error;

		VkSubmitInfo submit_info = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO};

		VkSemaphore wait_semaphores[] = {frame.image_semaphore};
		VkPipelineStageFlags wait_stages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};

		submit_info.waitSemaphoreCount = 1;
		submit_info.pWaitSemaphores = wait_semaphores;
		submit_info.pWaitDstStageMask = wait_stages;

		submit_info.commandBufferCount = 1;
		submit_info.pCommandBuffers = &frame.commands;

		VkSemaphore signal_semaphores[] = {ctx.swapchain.semaphores[ctx.image_index]};
		submit_info.signalSemaphoreCount = 1;
		submit_info.pSignalSemaphores = signal_semaphores;

		if (vkQueueSubmit(ctx.graphics_queue, 1, &submit_info, frame.in_flight_fence) != VK_SUCCESS)
			return Error;

		frame.serial = ++ctx.submitted_serial;
		ctx.recording = false;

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
