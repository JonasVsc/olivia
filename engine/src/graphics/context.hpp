#pragma once

#include "camera.hpp"
#include "core/arena.hpp"
#include "core/pool.hpp"
#include "gpu/frame.hpp"
#include "gpu/handles.hpp"

namespace olivia::graphics
{
	struct Mesh_T;

	struct InstanceBuffer
	{
		gpu::Buffer buffer{};
		uint64_t capacity{};
		uint64_t serial{};
		uint64_t used{};
	};

	struct CameraData
	{
		Matrix4 view;
		Matrix4 projection;
		Matrix4 view_projection;
	};

	struct Context
	{
		Camera camera{};
		CameraData camera_data{};

		MemoryPool mesh_pool{};
		MemoryArena draw_arena{};
		Mesh_T* meshes{};
		Mesh_T* first_batch{};
		Mesh_T* last_batch{};
		uint32_t instance_count{};
		InstanceBuffer instance_buffers[gpu::MAX_FRAMES_IN_FLIGHT]{};
		gpu::PipelineLayout mesh_layout{};
		gpu::Pipeline mesh_pipeline{};
	};

	extern Context g_context;

} // namespace olivia::graphics
