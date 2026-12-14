#pragma once

namespace olivia::sandbox
{
	struct FreeCamera
	{
		float yaw = 0;
		float pitch = -0.32f;
		float speed = 4.0f;
	};

	void init_camera(FreeCamera& controller);

	void update_camera(FreeCamera& controller, double delta_seconds);

} // namespace olivia::sandbox
