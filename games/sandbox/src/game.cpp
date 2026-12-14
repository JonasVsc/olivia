#include "free_camera.hpp"

#include <olivia.hpp>

#include <cmath>
#include <numbers>

namespace olivia
{
	namespace
	{
		using namespace graphics;

		constexpr float TAU = 2.0f * std::numbers::pi_v<float>;
		constexpr Vector3 X{1, 0, 0};
		constexpr Vector3 Y{0, 1, 0};
		constexpr Vector3 Z{0, 0, 1};

		struct Showcase
		{
			Mesh cube{};
			Mesh sphere{};
			Mesh plane{};
			Mesh quad{};
			sandbox::FreeCamera controller{};
			double time{};
		};

		void shutdown(void* user_data)
		{
			auto& scene = *static_cast<Showcase*>(user_data);
			mesh::destroy(scene.quad);
			mesh::destroy(scene.plane);
			mesh::destroy(scene.sphere);
			mesh::destroy(scene.cube);
		}

		Result init(void* user_data)
		{
			auto& scene = *static_cast<Showcase*>(user_data);
			scene.time = 0;
			if (mesh::create_primitive(Primitive::Cube, scene.cube) != Success || mesh::create_primitive(Primitive::Sphere, scene.sphere) != Success ||
				mesh::create_primitive(Primitive::Plane, scene.plane) != Success || mesh::create_primitive(Primitive::Quad, scene.quad) != Success)
			{
				shutdown(user_data);
				return Error;
			}

			sandbox::init_camera(scene.controller);
			return Success;
		}

		void pedestal(const Showcase& scene, float x, float z, float height, float width, uint32_t accent)
		{
			auto slab = [&](float y, float thickness, float size, MeshStyle style)
			{ mesh::draw(scene.cube, {.position = {x, y, z}, .scale = {size, thickness, size}}, style); };

			mesh::draw(scene.plane, {.position = {x, 0.004f, z}, .scale = {width + 0.12f, 1, width + 0.12f}}, {.color = 0x0a1027, .unlit = true});
			slab(0.045f, 0.09f, width, {0x364160});
			slab(height * 0.5f, height - 0.14f, width - 0.12f, {0x536183, 0x202945});
			slab(height - 0.11f, 0.048f, width, {.color = accent, .unlit = true});
			slab(height - 0.045f, 0.09f, width, {0x55658b});

			// Flatten the upper hemisphere so its latitude gradient becomes a soft radial shadow.
			const float size = width * 0.84f;
			mesh::draw(scene.sphere, {.position = {x, height, z}, .scale = {size, 0.03f, size}}, {0x111a34, 0x677ba8, true});
		}

		void planet(const Showcase& scene, float time)
		{
			const Vector3 center{0, 2.52f + 0.09f * std::sin(time), -0.65f};
			mesh::draw(scene.sphere, {.position = center, .scale = {2.05f, 2.05f, 2.05f}}, {0xfff5ba, 0xff762e});

			// The ring and satellite share a tilted orbital plane.
			const Quaternion tilt = Quaternion::from_axis_angle(Z, 0.35f) * Quaternion::from_axis_angle(X, 0.13f);
			constexpr int segments = 80;
			constexpr float radius = 1.67f;
			for (int i = 0; i < segments; ++i)
			{
				const Quaternion rotation = tilt * Quaternion::from_axis_angle(Y, TAU * i / segments);
				const Vector3 point = center + rotate(rotation, Z * radius);
				mesh::draw(scene.cube, {point, rotation, {radius * TAU / segments + 0.002f, 0.026f, 0.026f}}, {.color = 0xffcf80, .unlit = true});
			}

			const Vector3 satellite = center + rotate(tilt * Quaternion::from_axis_angle(Y, time * 0.85f + 1.1f), Z * radius);
			mesh::draw(scene.sphere, {.position = satellite, .scale = {0.26f, 0.26f, 0.26f}}, {0xfff5d8});
		}

		void diamond(const Showcase& scene, float time)
		{
			const Vector3 center{2.85f, 2.06f + 0.11f * std::sin(time + 2.0f), 0.5f};
			const Quaternion rotation =
				Quaternion::from_axis_angle(Y, -0.23f + 0.42f * std::sin(time * 0.7f)) * Quaternion::from_axis_angle(Z, TAU / 8 + 0.13f * std::sin(time));
			auto layer = [&](float size, float offset, MeshStyle style)
			{ mesh::draw(scene.quad, {center + rotate(rotation, Z * offset), rotation, {size, size, 1}}, style); };
			layer(1.54f, 0, {0x91fff1, 0x07b7bb, true});
			layer(1.36f, 0.006f, {0x102644, 0x205676, true});
			layer(1.30f, 0.012f, {0x76ffe4, 0x0090b0});
		}

		void update(void* user_data, double delta_seconds)
		{
			auto& scene = *static_cast<Showcase*>(user_data);
			scene.time += delta_seconds;
			const float time = static_cast<float>(scene.time);

			sandbox::update_camera(scene.controller, delta_seconds);

			pedestal(scene, -2.85f, 0.5f, 0.42f, 2.1f, 0xff637a);
			pedestal(scene, 0, -0.65f, 0.67f, 2.45f, 0xffbf59);
			pedestal(scene, 2.85f, 0.5f, 0.42f, 2.1f, 0x49f8db);

			const Quaternion spin = Quaternion::from_axis_angle(Y, 0.52f + time * 0.55f) * Quaternion::from_axis_angle(X, 0.28f);
			mesh::draw(scene.cube, {{-2.85f, 2.10f + 0.11f * std::sin(time + 4.0f), 0.5f}, spin, {1.44f, 1.44f, 1.44f}}, {0xff8f80, 0xf52d62});
			planet(scene, time);
			diamond(scene, time);
		}

	} // namespace

	Application create_application()
	{
		static Showcase scene;
		return {.user_data = &scene, .init = init, .update = update, .shutdown = shutdown};
	}

} // namespace olivia
