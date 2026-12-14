#include "mesh.hpp"
#include "mesh_internal.hpp"
#include "context.hpp"
#include "render.hpp"

#include "core/defer.hpp"
#include "core/guard.hpp"
#include "gpu/buffer.hpp"

#include <cstddef>
#include <new>

namespace olivia::graphics
{
	namespace
	{
		void discard_batch(Mesh mesh)
		{
			Context& ctx = g_context;
			if (mesh->prev_batch)
				mesh->prev_batch->next_batch = mesh->next_batch;
			else
				ctx.first_batch = mesh->next_batch;
			if (mesh->next_batch)
				mesh->next_batch->prev_batch = mesh->prev_batch;
			else
				ctx.last_batch = mesh->prev_batch;

			mesh->first_draw = nullptr;
			ctx.instance_count -= mesh->instance_count;
			mesh->instance_count = 0;
			mesh->last_draw = nullptr;
			mesh->prev_batch = mesh->next_batch = nullptr;
		}
	}

	void discard_draws()
	{
		while (g_context.first_batch)
			discard_batch(g_context.first_batch);
		arena::reset(g_context.draw_arena);
	}
} // namespace olivia::graphics

namespace olivia::graphics::mesh
{
	// mesh.slang reads two consecutive float4 values per vertex.
	static_assert(sizeof(Vertex) == 32 && offsetof(Vertex, normal) == 12 && offsetof(Vertex, uv) == 24);

	Result create(const MeshCreateInfo& info, Mesh& mesh)
	{
		Context& ctx = g_context;
		if (!ctx.mesh_pool || mesh || info.vertices.empty() || info.vertices.size() > UINT32_MAX || info.indices.empty() || info.indices.size() > UINT32_MAX ||
			info.indices.size() % 3)
			return Error;

		for (uint32_t index : info.indices)
			if (index >= info.vertices.size())
				return Error;

		void* storage = pool::allocate(ctx.mesh_pool, sizeof(Mesh_T), alignof(Mesh_T));
		if (!storage)
			return Error;
		defer_named(free_storage, pool::deallocate(storage));

		using Usage = gpu::BufferUsage;
		gpu::Buffer vertices = nullptr;
		gpu::Buffer indices = nullptr;
		defer_named(rollback, gpu::buffer::destroy(indices), gpu::buffer::destroy(vertices));

		guard(gpu::buffer::create({.size = info.vertices.size_bytes(), .usage = Usage::TransferDestination | Usage::DeviceAddress | Usage::Storage}, vertices));
		guard(gpu::buffer::create({.size = info.indices.size_bytes(), .usage = Usage::TransferDestination | Usage::Index}, indices));
		guard(gpu::buffer::upload(vertices, std::as_bytes(info.vertices)));
		guard(gpu::buffer::upload(indices, std::as_bytes(info.indices)));

		mesh = new (storage) Mesh_T{vertices, indices, gpu::buffer::device_address(vertices), static_cast<uint32_t>(info.indices.size()), nullptr, ctx.meshes};
		if (ctx.meshes)
			ctx.meshes->prev = mesh;
		ctx.meshes = mesh;
		rollback.dismiss();
		free_storage.dismiss();
		return Success;
	}

	Result draw(Mesh mesh, const Transform& transform, MeshStyle style)
	{
		Context& ctx = g_context;
		if (!mesh || !ctx.draw_arena || ctx.instance_count == UINT32_MAX)
			return Error;

		void* storage = arena::allocate(ctx.draw_arena, sizeof(MeshDraw), alignof(MeshDraw));
		if (!storage)
			return Error;

		auto* draw = new (storage) MeshDraw{transform, style, nullptr};
		if (mesh->last_draw)
			mesh->last_draw->next = draw;
		else
		{
			mesh->first_draw = draw;
			mesh->prev_batch = ctx.last_batch;
			if (ctx.last_batch)
				ctx.last_batch->next_batch = mesh;
			else
				ctx.first_batch = mesh;
			ctx.last_batch = mesh;
		}
		mesh->last_draw = draw;
		++mesh->instance_count;
		++ctx.instance_count;
		return Success;
	}

	void destroy(Mesh& mesh)
	{
		if (!mesh)
			return;

		Context& ctx = g_context;
		if (mesh->first_draw)
			discard_batch(mesh);

		if (mesh->prev)
			mesh->prev->next = mesh->next;
		else
			ctx.meshes = mesh->next;
		if (mesh->next)
			mesh->next->prev = mesh->prev;

		gpu::buffer::destroy(mesh->indices);
		gpu::buffer::destroy(mesh->vertices);
		pool::deallocate(mesh);
		mesh = nullptr;
	}

} // namespace olivia::graphics::mesh
