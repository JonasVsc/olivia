#include "commands.hpp"
#include "context.hpp"
#include "buffer_internal.hpp"
#include "pipeline_internal.hpp"
#include "pipeline_layout_internal.hpp"

#include "core/guard.hpp"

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
		source->protected_bytes = source->size;
		destination->protected_bytes = destination->size;
		return Success;
	}

	Result begin_rendering(const RenderingInfo& info)
	{
		Context& ctx = g_context;
		if (!ctx.recording || ctx.rendering)
			return Error;

		VkCommandBuffer commands = ctx.frames[ctx.frame_index].commands;
		VkRect2D area = {.extent = ctx.swapchain.extent};

		VkRenderingAttachmentInfo color = {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
										   .imageView = ctx.swapchain.views[ctx.image_index],
										   .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
										   .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
										   .storeOp = VK_ATTACHMENT_STORE_OP_STORE};
		std::copy_n(info.clear_color, 4, color.clearValue.color.float32);

		if (info.depth_test)
			guard(prepare_depth(commands));

		VkRenderingAttachmentInfo depth = {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
										   .imageView = ctx.depth.view,
										   .imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
										   .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
										   .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
										   .clearValue = {.depthStencil = {1.0f, 0}}};
		VkRenderingInfo rendering = {.sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
									 .renderArea = area,
									 .layerCount = 1,
									 .colorAttachmentCount = 1,
									 .pColorAttachments = &color,
									 .pDepthAttachment = info.depth_test ? &depth : nullptr};

		// A later rendering scope clears the same swapchain image after the preceding store.
		if (ctx.color_written)
		{
			constexpr auto stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
			VkMemoryBarrier barrier = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
									   .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
									   .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT};
			vkCmdPipelineBarrier(commands, stage, stage, 0, 1, &barrier, 0, nullptr, 0, nullptr);
		}
		vkCmdBeginRendering(commands, &rendering);
		ctx.color_written = true;
		ctx.rendering = true;
		ctx.rendering_with_depth = info.depth_test;
		ctx.pipeline_bound = false;

		VkViewport viewport = {.width = static_cast<float>(area.extent.width), .height = static_cast<float>(area.extent.height), .maxDepth = 1.0f};

		vkCmdSetViewport(commands, 0, 1, &viewport);
		vkCmdSetScissor(commands, 0, 1, &area);
		return Success;
	}

	Result bind_pipeline(Pipeline pipeline)
	{
		Context& ctx = g_context;
		if (!ctx.rendering || !pipeline || pipeline->color_format != ctx.swapchain.format.format || pipeline->depth_test != ctx.rendering_with_depth)
			return Error;

		vkCmdBindPipeline(ctx.frames[ctx.frame_index].commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline->handle);
		ctx.pipeline_bound = true;
		return Success;
	}

	Result push_constants(PipelineLayout layout, std::span<const std::byte> data)
	{
		Context& ctx = g_context;
		if (!ctx.rendering || !layout || data.empty() || data.size() % 4 || data.size() > layout->push_constant_size)
			return Error;

		vkCmdPushConstants(ctx.frames[ctx.frame_index].commands, layout->handle, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0,
						   static_cast<uint32_t>(data.size()), data.data());
		return Success;
	}

	Result use_shader_buffer(Buffer buffer, uint64_t end)
	{
		Context& ctx = g_context;
		if (!ctx.recording || !buffer || !buffer->address || !end || (end != UINT64_MAX && end > buffer->size))
			return Error;

		const uint64_t serial = ctx.submitted_serial + 1;
		if (buffer->last_use <= ctx.completed_serial)
			buffer->protected_bytes = 0;
		else if (buffer->last_use != serial)
			buffer->protected_bytes = buffer->size;

		buffer->protected_bytes = std::max(buffer->protected_bytes, end == UINT64_MAX ? buffer->size : end);
		buffer->last_use = serial;
		return Success;
	}

	Result draw_indexed(Buffer indices, uint32_t count, uint32_t instance_count)
	{
		Context& ctx = g_context;
		if (!ctx.rendering || !ctx.pipeline_bound || !indices || !(indices->usage & VK_BUFFER_USAGE_INDEX_BUFFER_BIT) || !count ||
			count > indices->size / sizeof(uint32_t) || !instance_count)
			return Error;

		auto commands = ctx.frames[ctx.frame_index].commands;
		vkCmdBindIndexBuffer(commands, indices->handle, 0, VK_INDEX_TYPE_UINT32);
		vkCmdDrawIndexed(commands, count, instance_count, 0, 0, 0);
		indices->last_use = ctx.submitted_serial + 1;
		indices->protected_bytes = indices->size;
		return Success;
	}

	void end_rendering()
	{
		Context& ctx = g_context;
		vkCmdEndRendering(ctx.frames[ctx.frame_index].commands);
		ctx.rendering = false;
	}

} // namespace olivia::gpu
