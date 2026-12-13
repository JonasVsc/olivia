#include "resources.hpp"
#include "context.hpp"

#include "core/defer.hpp"
#include "core/guard.hpp"
#include "core/pool.hpp"

#include <new>

namespace olivia::gpu
{
	struct PipelineLayout_T
	{
		VkPipelineLayout handle;
	};

	struct Pipeline_T
	{
		VkPipeline handle;
	};

} // namespace olivia::gpu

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

		layout = new (storage) PipelineLayout_T{handle};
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

namespace olivia::gpu::pipeline
{
	namespace
	{
		Result create_shader_module(std::span<const uint32_t> code, VkShaderModule& module)
		{
			if (code.size() < 5 || code[0] != 0x07230203)
				return Error;

			VkShaderModuleCreateInfo module_ci = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = code.size_bytes(), .pCode = code.data()};

			if (vkCreateShaderModule(g_context.device, &module_ci, nullptr, &module) != VK_SUCCESS)
				return Error;

			return Success;
		}

		Result create_graphics_pipeline(VkShaderModule shader, VkPipelineLayout layout, VkPipeline& handle)
		{
			VkPipelineShaderStageCreateInfo stages[] = {
				{.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = shader, .pName = "vertexMain"},
				{.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
				 .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
				 .module = shader,
				 .pName = "fragmentMain"}};

			VkPipelineVertexInputStateCreateInfo vertex_input = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};

			VkPipelineInputAssemblyStateCreateInfo assembly = {.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
															   .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};

			VkPipelineViewportStateCreateInfo viewport = {
				.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1};

			VkPipelineRasterizationStateCreateInfo rasterization = {.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
																	.polygonMode = VK_POLYGON_MODE_FILL,
																	.cullMode = VK_CULL_MODE_NONE,
																	.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
																	.lineWidth = 1.0f};

			VkPipelineMultisampleStateCreateInfo multisample = {.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
																.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};

			VkPipelineColorBlendAttachmentState attachment = {.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT |
																				VK_COLOR_COMPONENT_A_BIT};

			VkPipelineColorBlendStateCreateInfo blend = {
				.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1, .pAttachments = &attachment};

			VkDynamicState states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
			VkPipelineDynamicStateCreateInfo dynamic = {
				.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = 2, .pDynamicStates = states};

			VkPipelineRenderingCreateInfo rendering = {.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
													   .colorAttachmentCount = 1,
													   .pColorAttachmentFormats = &g_context.swapchain.format.format};

			VkGraphicsPipelineCreateInfo pipeline_ci = {.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
														.pNext = &rendering,
														.stageCount = 2,
														.pStages = stages,
														.pVertexInputState = &vertex_input,
														.pInputAssemblyState = &assembly,
														.pViewportState = &viewport,
														.pRasterizationState = &rasterization,
														.pMultisampleState = &multisample,
														.pColorBlendState = &blend,
														.pDynamicState = &dynamic,
														.layout = layout};

			if (vkCreateGraphicsPipelines(g_context.device, VK_NULL_HANDLE, 1, &pipeline_ci, nullptr, &handle) != VK_SUCCESS)
				return Error;

			return Success;
		}

	} // namespace

	Result create(const PipelineCreateInfo& info, Pipeline& pipeline)
	{
		Context& ctx = g_context;
		if (pipeline || !info.layout || !ctx.device || !ctx.pipeline_pool || ctx.swapchain.format.format == VK_FORMAT_UNDEFINED)
			return Error;

		VkShaderModule shader;
		guard(create_shader_module(info.shader, shader));
		defer(vkDestroyShaderModule(ctx.device, shader, nullptr));

		void* storage = pool::allocate(ctx.pipeline_pool, sizeof(Pipeline_T), alignof(Pipeline_T));
		if (!storage)
			return Error;
		defer_named(free_storage, pool::deallocate(storage));

		VkPipeline handle;
		guard(create_graphics_pipeline(shader, info.layout->handle, handle));

		pipeline = new (storage) Pipeline_T{handle};
		free_storage.dismiss();
		return Success;
	}

	void destroy(Pipeline& pipeline)
	{
		if (!pipeline)
			return;

		vkDestroyPipeline(g_context.device, pipeline->handle, nullptr);
		pool::deallocate(pipeline);
		pipeline = nullptr;
	}

} // namespace olivia::gpu::pipeline
