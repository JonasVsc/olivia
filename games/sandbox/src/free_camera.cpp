#include "free_camera.hpp"

#include <graphics/camera.hpp>
#include <platform/accessors.hpp>
#include <platform/input.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace olivia::sandbox
{
	namespace
	{
		constexpr Vector3 UP{0, 1, 0};
		constexpr float SENSITIVITY = 0.0015f;
		constexpr float MAX_PITCH = 89.0f * std::numbers::pi_v<float> / 180.0f;

		Quaternion orientation(const FreeCamera& controller)
		{
			return Quaternion::from_axis_angle(UP, controller.yaw) * Quaternion::from_axis_angle({1, 0, 0}, controller.pitch);
		}
	} // namespace

	void init_camera(FreeCamera& controller)
	{
		controller = {};
		int32_t width, height;
		float distance = 12.8f;
		if (platform::get_size(width, height) && width > 0)
			distance = std::max(distance, 17.0f * height / width);

		auto& camera = graphics::camera();
		camera.fov = 32;
		camera.transform.rotation = orientation(controller);
		camera.transform.position = Vector3{0, 1.6f, 0} + rotate(camera.transform.rotation, {0, 0, distance});
	}

	void update_camera(FreeCamera& controller, double delta_seconds)
	{
		using platform::Key;
		const auto& input = platform::input();
		if (platform::set_relative_mouse(input.mouse_right) != Success || !input.mouse_right)
			return;

		if (input.scroll_y != 0)
			controller.speed = std::clamp(controller.speed * std::pow(1.25f, input.scroll_y), 0.1f, 100.0f);

		// Mouse deltas already measure displacement over this frame.
		controller.yaw = std::remainder(controller.yaw - input.mouse_dx * SENSITIVITY, 2.0f * std::numbers::pi_v<float>);
		controller.pitch = std::clamp(controller.pitch - input.mouse_dy * SENSITIVITY, -MAX_PITCH, MAX_PITCH);

		auto& transform = graphics::camera().transform;
		transform.rotation = orientation(controller);

		const float right = input.down(Key::D) - input.down(Key::A);
		const float forward = input.down(Key::W) - input.down(Key::S);
		const float up = input.down(Key::E) - input.down(Key::Q);
		Vector3 direction = rotate(transform.rotation, {right, 0, -forward}) + UP * up;
		if (dot(direction, direction) > 1.0f)
			direction = normalize(direction);

		transform.position += direction * (controller.speed * static_cast<float>(delta_seconds));
	}

} // namespace olivia::sandbox
