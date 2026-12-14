#include "mesh.hpp"

#include <cmath>
#include <numbers>

namespace olivia::graphics::mesh
{
	namespace
	{
		// Unit tangent and bitangent define the winding and the outward normal.
		void face(Vertex* vertices, uint32_t* indices, uint32_t base, Vector3 center, Vector3 tangent, Vector3 bitangent)
		{
			const Vector3 normal = cross(tangent, bitangent);
			const Vector3 origin = center - (tangent + bitangent) * 0.5f;
			vertices[base] = {origin, normal, {0, 1}};
			vertices[base + 1] = {origin + tangent, normal, {1, 1}};
			vertices[base + 2] = {origin + tangent + bitangent, normal, {1, 0}};
			vertices[base + 3] = {origin + bitangent, normal, {0, 0}};

			indices[0] = base;
			indices[1] = base + 1;
			indices[2] = base + 2;
			indices[3] = base;
			indices[4] = base + 2;
			indices[5] = base + 3;
		}

		Result create_surface(Vector3 bitangent, Mesh& mesh)
		{
			Vertex vertices[4];
			uint32_t indices[6];
			face(vertices, indices, 0, {}, {1, 0, 0}, bitangent);
			return create({vertices, indices}, mesh);
		}

		Result create_cube(Mesh& mesh)
		{
			Vertex vertices[24];
			uint32_t indices[36];
			for (uint32_t axis = 0; axis < 3; ++axis)
			{
				Vector3 normal{}, tangent{}, bitangent{};
				normal[axis] = 1;
				tangent[(axis + 1) % 3] = 1;
				bitangent[(axis + 2) % 3] = 1;

				face(vertices, indices + axis * 12, axis * 8, normal * 0.5f, tangent, bitangent);
				face(vertices, indices + axis * 12 + 6, axis * 8 + 4, normal * -0.5f, -tangent, bitangent);
			}
			return create({vertices, indices}, mesh);
		}

		Result create_sphere(Mesh& mesh)
		{
			constexpr uint32_t slices = 32;
			constexpr uint32_t stacks = 16;
			constexpr uint32_t stride = slices + 1;
			constexpr uint32_t north = (stacks - 1) * stride;
			constexpr uint32_t south = north + slices;
			constexpr float pi = std::numbers::pi_v<float>;

			Vertex vertices[south + slices];
			uint32_t indices[6 * slices * (stacks - 1)];
			for (uint32_t row = 0; row < stacks - 1; ++row)
			{
				const float v = float(row + 1) / stacks;
				const float radius = std::sin(pi * v);
				const float y = std::cos(pi * v);
				for (uint32_t col = 0; col <= slices; ++col)
				{
					const float u = float(col) / slices;
					// Close the seam exactly while keeping distinct UVs.
					const float angle = col == slices ? 0.0f : 2.0f * pi * u;
					const Vector3 normal{radius * std::cos(angle), y, radius * std::sin(angle)};
					vertices[row * stride + col] = {normal * 0.5f, normal, {u, v}};
				}
			}

			uint32_t count = 0;
			auto triangle = [&](uint32_t a, uint32_t b, uint32_t c)
			{
				indices[count++] = a;
				indices[count++] = b;
				indices[count++] = c;
			};

			for (uint32_t col = 0; col < slices; ++col)
			{
				// One vertex per polar triangle keeps UVs local and avoids degenerate triangles.
				const float u = (float(col) + 0.5f) / slices;
				vertices[north + col] = {{0, 0.5f, 0}, {0, 1, 0}, {u, 0}};
				vertices[south + col] = {{0, -0.5f, 0}, {0, -1, 0}, {u, 1}};

				triangle(north + col, col + 1, col);
				uint32_t a = col;
				for (uint32_t row = 0; row < stacks - 2; ++row, a += stride)
				{
					triangle(a, a + 1, a + stride);
					triangle(a + 1, a + stride + 1, a + stride);
				}
				triangle(a, a + 1, south + col);
			}
			return create({vertices, indices}, mesh);
		}

	} // namespace

	Result create_primitive(Primitive primitive, Mesh& mesh)
	{
		if (mesh)
			return Error;

		switch (primitive)
		{
		case Primitive::Cube:
			return create_cube(mesh);
		case Primitive::Sphere:
			return create_sphere(mesh);
		case Primitive::Plane:
			return create_surface({0, 0, -1}, mesh);
		case Primitive::Quad:
			return create_surface({0, 1, 0}, mesh);
		default:
			return Error;
		}
	}

} // namespace olivia::graphics::mesh
