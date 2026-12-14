#include "update.hpp"
#include "context.hpp"

#include "gpu/frame.hpp"

#include <cmath>
#include <numbers>

namespace olivia::graphics
{
	namespace
	{
		Matrix4 calculate_view(const Transform& transform)
		{
			// Invert the camera pose, ignoring scale.
			Transform inverse{};
			inverse.rotation = conjugate(transform.rotation);
			inverse.position = rotate(inverse.rotation, -transform.position);
			return inverse.to_matrix();
		}

		Matrix4 calculate_projection(const Camera& camera, float aspect)
		{
			const float half_fov = camera.fov * (std::numbers::pi_v<float> / 360.0f);
			const float focal = 1.0f / std::tan(half_fov);
			const float depth = camera.far_plane / (camera.near_plane - camera.far_plane);

			Matrix4 projection;
			projection[0] = {focal / aspect, 0, 0, 0};
			projection[1] = {0, -focal, 0, 0};
			projection[2] = {0, 0, depth, -1};
			projection[3] = {0, 0, depth * camera.near_plane, 0};
			return projection;
		}

		void update_camera()
		{
			const auto& camera = g_context.camera;
			auto& data = g_context.camera_data;
			data.view = calculate_view(camera.transform);
			data.projection = calculate_projection(camera, gpu::frame_aspect_ratio());
			data.view_projection = data.projection * data.view;
		}
	}

	void update()
	{
		update_camera();
	}

} // namespace olivia::graphics
