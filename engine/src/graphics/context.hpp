#pragma once

#include "camera.hpp"

namespace olivia::graphics
{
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
	};

	extern Context g_context;

} // namespace olivia::graphics
