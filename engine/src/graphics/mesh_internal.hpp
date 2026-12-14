#pragma once

#include "mesh.hpp"
#include "gpu/handles.hpp"

namespace olivia::graphics
{
	struct MeshDraw
	{
		Transform transform;
		MeshStyle style;
		MeshDraw* next;
	};

	struct Mesh_T
	{
		gpu::Buffer vertices;
		gpu::Buffer indices;
		uint64_t vertex_address;
		uint32_t index_count;

		Mesh prev;
		Mesh next;

		// One batch per mesh for the current opaque pipeline.
		Mesh prev_batch{};
		Mesh next_batch{};
		MeshDraw* first_draw{};
		MeshDraw* last_draw{};
		uint32_t instance_count{};
	};
} // namespace olivia::graphics
