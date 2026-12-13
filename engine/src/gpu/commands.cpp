#include "commands.hpp"
#include "context.hpp"

#include <algorithm>

namespace olivia::gpu
{
	void begin_rendering(const RenderingInfo& info)
	{
		Context& ctx = g_context;
		VkCommandBuffer commands = ctx.frames[ctx.frame_index].commands;
		VkRect2D area = {.extent = ctx.swapchain.extent};

		VkRenderingAttachmentInfo color = {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
										   .imageView = ctx.swapchain.views[ctx.image_index],
										   .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
										   .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
										   .storeOp = VK_ATTACHMENT_STORE_OP_STORE};
		std::copy_n(info.clear_color, 4, color.clearValue.color.float32);

		VkRenderingInfo rendering = {
			.sType = VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = area, .layerCount = 1, .colorAttachmentCount = 1, .pColorAttachments = &color};

		vkCmdBeginRendering(commands, &rendering);

		VkViewport viewport = {.width = static_cast<float>(area.extent.width), .height = static_cast<float>(area.extent.height), .maxDepth = 1.0f};

		vkCmdSetViewport(commands, 0, 1, &viewport);
		vkCmdSetScissor(commands, 0, 1, &area);
	}

	void end_rendering()
	{
		Context& ctx = g_context;
		vkCmdEndRendering(ctx.frames[ctx.frame_index].commands);
	}

} // namespace olivia::gpu
