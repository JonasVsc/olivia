#include "render.hpp"
#include "context.hpp"
#include "mesh_internal.hpp"

#include "core/defer.hpp"
#include "core/guard.hpp"
#include "gpu/buffer.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/pipeline_layout.hpp"
#include "gpu/commands.hpp"

#include "mesh.spv.h"

#include <bit>
#include <cstring>

namespace olivia::graphics
{
	struct InstanceData
	{
		Quaternion rotation;
		Vector3 position;
		uint32_t color;
		Vector3 scale;
		uint32_t bottom_color;
		Vector3 inverse_scale;
		uint32_t unlit;
	};

	namespace
	{
		struct DrawConstants
		{
			uint64_t vertex_address;
			uint64_t instance_address;
			Matrix4 view_projection;
		};

		static_assert(offsetof(InstanceData, color) == 28 && offsetof(InstanceData, bottom_color) == 44 && offsetof(InstanceData, unlit) == 60);
		static_assert(sizeof(InstanceData) == 64 && offsetof(DrawConstants, view_projection) == 16 && sizeof(DrawConstants) == 80);

		Result prepare_pipeline()
		{
			Context& ctx = g_context;
			if (!ctx.mesh_layout)
				guard(gpu::pipeline_layout::create({.push_constant_size = sizeof(DrawConstants)}, ctx.mesh_layout));

			if (gpu::pipeline::matches_swapchain(ctx.mesh_pipeline))
				return Success;

			// The swapchain is recreated only after the device becomes idle.
			gpu::pipeline::destroy(ctx.mesh_pipeline);
			return gpu::pipeline::create({.shader = mesh_shader, .layout = ctx.mesh_layout, .depth_test = true}, ctx.mesh_pipeline);
		}

		InstanceData make_instance(const MeshDraw& draw)
		{
			const auto reciprocal = [](float s) { return s != 0 ? 1.0f / s : 0.0f; };
			const auto& scale = draw.transform.scale;
			return {.rotation = normalize(draw.transform.rotation),
					.position = draw.transform.position,
					.color = draw.style.color,
					.scale = scale,
					.bottom_color = draw.style.bottom_color == UINT32_MAX ? draw.style.color : draw.style.bottom_color,
					.inverse_scale = {reciprocal(scale.x), reciprocal(scale.y), reciprocal(scale.z)},
					.unlit = draw.style.unlit};
		}

		void write_instances(std::span<std::byte> destination, const void* source)
		{
			const auto& ctx = *static_cast<const Context*>(source);
			for (Mesh mesh = ctx.first_batch; mesh; mesh = mesh->next_batch)
			{
				for (auto* draw = mesh->first_draw; draw; draw = draw->next)
				{
					const auto instance = make_instance(*draw);
					std::memcpy(destination.data(), &instance, sizeof(instance));
					destination = destination.subspan(sizeof(instance));
				}
			}
		}

		Result prepare_instances(uint64_t serial, uint64_t& address)
		{
			Context& ctx = g_context;
			auto& slot = ctx.instance_buffers[gpu::frame_index()];
			// Earlier passes in this recording still reference their ranges.
			uint64_t first = slot.serial == serial ? slot.used : 0;
			const uint64_t required = first + ctx.instance_count;
			if (required > slot.capacity)
			{
				const uint64_t capacity = std::bit_ceil(required);
				using Usage = gpu::BufferUsage;
				gpu::Buffer buffer = nullptr;
				const gpu::BufferCreateInfo info{
					.size = capacity * sizeof(InstanceData), .usage = Usage::Storage | Usage::DeviceAddress, .memory = gpu::BufferMemory::Upload};
				guard(gpu::buffer::create(info, buffer));
				gpu::buffer::destroy(slot.buffer);
				slot = {buffer, capacity};
				first = 0;
			}

			const uint64_t offset = first * sizeof(InstanceData);
			guard(gpu::buffer::write_mapped(slot.buffer, offset, ctx.instance_count * sizeof(InstanceData), write_instances, &ctx));
			guard(gpu::use_shader_buffer(slot.buffer, (first + ctx.instance_count) * sizeof(InstanceData)));
			slot.serial = serial;
			slot.used = first + ctx.instance_count;
			address = gpu::buffer::device_address(slot.buffer) + offset;
			return Success;
		}

	} // namespace

	Result render()
	{
		defer(discard_draws());
		Context& ctx = g_context;
		const uint64_t serial = gpu::frame_serial();
		if (!serial)
			return Error;

		uint64_t address = 0;
		if (ctx.first_batch)
		{
			guard(prepare_pipeline());
			guard(prepare_instances(serial, address));
		}

		guard(gpu::begin_rendering({.clear_color{0.1f, 0.1f, 0.1f, 1.0f}, .depth_test = ctx.first_batch != nullptr}));
		defer(gpu::end_rendering());
		if (!ctx.first_batch)
			return Success;

		guard(gpu::bind_pipeline(ctx.mesh_pipeline));
		for (Mesh mesh = ctx.first_batch; mesh; mesh = mesh->next_batch)
		{
			const DrawConstants constants{mesh->vertex_address, address, ctx.camera_data.view_projection};
			guard(gpu::use_shader_buffer(mesh->vertices));
			guard(gpu::push_constants(ctx.mesh_layout, std::as_bytes(std::span(&constants, 1))));
			guard(gpu::draw_indexed(mesh->indices, mesh->index_count, mesh->instance_count));
			address += mesh->instance_count * sizeof(InstanceData);
		}
		return Success;
	}

} // namespace olivia::graphics
