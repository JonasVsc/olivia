#include "pipeline_layout.hpp"
#include "pipeline_layout_internal.hpp"
#include "context.hpp"

#include "core/defer.hpp"
#include "core/pool.hpp"

#include <new>

namespace olivia::gpu::pipeline_layout
{
	Result create(const PipelineLayoutCreateInfo& info, PipelineLayout& layout)
	{
		Context& ctx = g_context;
		if (layout || !ctx.device || !ctx.pipeline_layout_pool)
			return Error;

		VkPipelineLayoutCreateInfo layout_ci = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
		VkPushConstantRange range = {.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, .size = info.push_constant_size};

		if (info.push_constant_size)
		{
			VkPhysicalDeviceProperties properties;
			vkGetPhysicalDeviceProperties(ctx.physical_device, &properties);
			if (info.push_constant_size % 4 || info.push_constant_size > properties.limits.maxPushConstantsSize)
				return Error;

			layout_ci.pushConstantRangeCount = 1;
			layout_ci.pPushConstantRanges = &range;
		}

		void* storage = pool::allocate(ctx.pipeline_layout_pool, sizeof(PipelineLayout_T), alignof(PipelineLayout_T));
		if (!storage)
			return Error;
		defer_named(free_storage, pool::deallocate(storage));

		VkPipelineLayout handle;
		if (vkCreatePipelineLayout(ctx.device, &layout_ci, nullptr, &handle) != VK_SUCCESS)
			return Error;

		layout = new (storage) PipelineLayout_T{handle, info.push_constant_size};
		free_storage.dismiss();
		return Success;
	}

	void destroy(PipelineLayout& layout)
	{
		if (!layout)
			return;

		vkDestroyPipelineLayout(g_context.device, layout->handle, nullptr);
		pool::deallocate(layout);
		layout = nullptr;
	}

} // namespace olivia::gpu::pipeline_layout
