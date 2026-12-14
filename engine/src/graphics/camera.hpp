#pragma once

#include "math/transform.hpp"

namespace olivia::graphics
{
	struct Camera
	{
		Transform transform{};
		float fov = 60.0f;
		float near_plane = 0.1f;
		float far_plane = 1000.0f;
	};

	Camera& camera();

} // namespace olivia::graphics
