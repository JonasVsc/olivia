#include "init.hpp"
#include "context.hpp"
#include "mesh.hpp"
#include "render.hpp"

#include "core/guard.hpp"
#include "gpu/buffer.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/pipeline_layout.hpp"

namespace olivia::graphics
{
	Context g_context{};

	Result init()
	{
		Context& ctx = g_context;
		if (ctx.mesh_pool)
			return Error;

		guard(pool::create(ctx.mesh_pool));
		if (arena::create(ctx.draw_arena) != Success)
		{
			pool::destroy(ctx.mesh_pool);
			return Error;
		}
		return Success;
	}

	void destroy()
	{
		Context& ctx = g_context;
		discard_draws();
		while (ctx.meshes)
		{
			Mesh mesh = ctx.meshes;
			mesh::destroy(mesh);
		}
		for (auto& slot : ctx.instance_buffers)
			gpu::buffer::destroy(slot.buffer);
		gpu::pipeline::destroy(ctx.mesh_pipeline);
		gpu::pipeline_layout::destroy(ctx.mesh_layout);
		arena::destroy(ctx.draw_arena);
		pool::destroy(ctx.mesh_pool);
		ctx = {};
	}

} // namespace olivia::graphics
