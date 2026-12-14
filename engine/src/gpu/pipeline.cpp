#include "pipeline.hpp"
#include "pipeline_internal.hpp"
#include "pipeline_layout_internal.hpp"
#include "context.hpp"

#include "core/defer.hpp"
#include "core/guard.hpp"
#include "core/pool.hpp"

#include <new>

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

		Result create_graphics_pipeline(VkShaderModule shader, const PipelineCreateInfo& info, VkPipeline& handle)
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

			VkPipelineDepthStencilStateCreateInfo depth = {.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
														   .depthTestEnable = VK_TRUE,
														   .depthWriteEnable = VK_TRUE,
														   .depthCompareOp = VK_COMPARE_OP_LESS};
			VkPipelineRenderingCreateInfo rendering = {.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
													   .colorAttachmentCount = 1,
													   .pColorAttachmentFormats = &g_context.swapchain.format.format,
													   .depthAttachmentFormat = info.depth_test ? depth_format() : VK_FORMAT_UNDEFINED};

			VkGraphicsPipelineCreateInfo pipeline_ci = {.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
														.pNext = &rendering,
														.stageCount = 2,
														.pStages = stages,
														.pVertexInputState = &vertex_input,
														.pInputAssemblyState = &assembly,
														.pViewportState = &viewport,
														.pRasterizationState = &rasterization,
														.pMultisampleState = &multisample,
														.pDepthStencilState = info.depth_test ? &depth : nullptr,
														.pColorBlendState = &blend,
														.pDynamicState = &dynamic,
														.layout = info.layout->handle};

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
		guard(create_graphics_pipeline(shader, info, handle));

		pipeline = new (storage) Pipeline_T{handle, ctx.swapchain.format.format, info.depth_test};
		free_storage.dismiss();
		return Success;
	}

	bool matches_swapchain(Pipeline pipeline)
	{
		return pipeline && pipeline->color_format == g_context.swapchain.format.format;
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
