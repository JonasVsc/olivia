#pragma once

#include "core/types.hpp"
#include "math/transform.hpp"

#include <cstdint>
#include <span>

namespace olivia::graphics
{
	struct Mesh_T;
	using Mesh = Mesh_T*;

	struct Vertex
	{
		Vector3 position;
		Vector3 normal;
		Vector2 uv;
	};

	struct MeshCreateInfo
	{
		std::span<const Vertex> vertices;
		std::span<const uint32_t> indices;
	};

	struct MeshStyle
	{
		// sRGB, 0xRRGGBB. Set bottom_color for a gradient along the V coordinate.
		uint32_t color = 0xc5d7ec;
		uint32_t bottom_color = UINT32_MAX;
		bool unlit = false;
	};

	// Unit dimensions, centered at the origin. Plane faces +Y, quad faces +Z.
	enum class Primitive : uint8_t
	{
		Cube,
		Sphere,
		Plane,
		Quad
	};
} // namespace olivia::graphics

namespace olivia::graphics::mesh
{
	// Indexed triangle list. Both spans may be released when create returns.
	Result create(const MeshCreateInfo& info, Mesh& mesh);

	Result create_primitive(Primitive primitive, Mesh& mesh);

	// Queue one instance for the current update. Opaque draws are grouped by mesh,
	// preserving order within each group. Destroying the mesh cancels unrecorded draws.
	Result draw(Mesh mesh, const Transform& transform = {}, MeshStyle style = {});

	void destroy(Mesh& mesh);

} // namespace olivia::graphics::mesh
