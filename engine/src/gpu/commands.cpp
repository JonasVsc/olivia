#include "commands.hpp"
#include "context.hpp"
#include "buffer_internal.hpp"

#include <algorithm>

namespace olivia::gpu
{
	namespace
	{
		constexpr VkPipelineStageFlags SHADER_STAGES =
			VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
		constexpr VkBufferUsageFlags SHADER_STORAGE = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;

		struct BufferAccess
		{
			VkPipelineStageFlags stages;
			VkAccessFlags access;
		};

		BufferAccess buffer_consumers(Buffer destination)
		{
			VkPipelineStageFlags stages = 0;
			VkAccessFlags access = 0;
			const auto usage = destination->usage;
			if (usage & VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)
			{
				stages |= VK_PIPELINE_STAGE_VERTEX_INPUT_BIT;
				access |= VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT;
			}
			if (usage & VK_BUFFER_USAGE_INDEX_BUFFER_BIT)
			{
				stages |= VK_PIPELINE_STAGE_VERTEX_INPUT_BIT;
				access |= VK_ACCESS_INDEX_READ_BIT;
			}
			if (usage & VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT)
			{
				stages |= VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT;
				access |= VK_ACCESS_INDIRECT_COMMAND_READ_BIT;
			}
			if (usage & (VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | SHADER_STORAGE))
			{
				stages |= SHADER_STAGES;
				if (usage & VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)
					access |= VK_ACCESS_UNIFORM_READ_BIT;
				if (usage & SHADER_STORAGE)
					access |= VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
			}
			if (destination->memory == BufferMemory::Readback)
			{
				stages |= VK_PIPELINE_STAGE_HOST_BIT;
				access |= VK_ACCESS_HOST_READ_BIT;
			}
			return {stages, access};
		}

	} // namespace

	Result copy_buffer(Buffer source, Buffer destination, uint64_t size, uint64_t source_offset, uint64_t destination_offset)
	{
		Context& ctx = g_context;
		if (!ctx.recording || ctx.rendering || source == destination)
			return Error;

		if (!valid_buffer_range(source, source_offset, size) || !valid_buffer_range(destination, destination_offset, size))
			return Error;

		if (!(source->usage & VK_BUFFER_USAGE_TRANSFER_SRC_BIT) || !(destination->usage & VK_BUFFER_USAGE_TRANSFER_DST_BIT))
			return Error;

		VkCommandBuffer commands = ctx.frames[ctx.frame_index].commands;
		const auto consumers = buffer_consumers(destination);

		// Order copies against previous writes to the source and any use of the destination.
		VkPipelineStageFlags previous = 0;
		if ((source->last_use && (source->usage & VK_BUFFER_USAGE_TRANSFER_DST_BIT)) || destination->last_use)
			previous |= VK_PIPELINE_STAGE_TRANSFER_BIT;
		if (source->usage & SHADER_STORAGE)
			previous |= SHADER_STAGES;
		if (destination->last_use || destination->address)
			previous |= consumers.stages & ~VK_PIPELINE_STAGE_HOST_BIT;

		if (previous)
		{
			VkMemoryBarrier barrier = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
									   .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT,
									   .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT};
			vkCmdPipelineBarrier(commands, previous, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 1, &barrier, 0, nullptr, 0, nullptr);
		}

		VkBufferCopy region = {.srcOffset = source_offset, .dstOffset = destination_offset, .size = size};
		vkCmdCopyBuffer(commands, source->handle, destination->handle, 1, &region);

		if (consumers.stages)
		{
			VkBufferMemoryBarrier barrier = {.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,
											 .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
											 .dstAccessMask = consumers.access,
											 .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
											 .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
											 .buffer = destination->handle,
											 .offset = destination_offset,
											 .size = size};
			vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, consumers.stages, 0, 0, nullptr, 1, &barrier, 0, nullptr);
		}

		source->last_use = ctx.submitted_serial + 1;
		destination->last_use = ctx.submitted_serial + 1;
		return Success;
	}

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
		ctx.rendering = true;

		VkViewport viewport = {.width = static_cast<float>(area.extent.width), .height = static_cast<float>(area.extent.height), .maxDepth = 1.0f};

		vkCmdSetViewport(commands, 0, 1, &viewport);
		vkCmdSetScissor(commands, 0, 1, &area);
	}

	void end_rendering()
	{
		Context& ctx = g_context;
		vkCmdEndRendering(ctx.frames[ctx.frame_index].commands);
		ctx.rendering = false;
	}

} // namespace olivia::gpu
