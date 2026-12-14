#pragma once

#include "vector.hpp"

#include <cassert>

namespace olivia
{
	// Column-major storage. M * v multiplies a column vector.
	struct Matrix4
	{
		Vector4 columns[4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};

		constexpr Vector4& operator[](std::size_t column)
		{
			assert(column < 4);
			return columns[column];
		}

		constexpr const Vector4& operator[](std::size_t column) const
		{
			assert(column < 4);
			return columns[column];
		}

		constexpr bool operator==(const Matrix4&) const = default;
	};

	constexpr Vector4 operator*(const Matrix4& m, Vector4 v)
	{
		return m[0] * v.x + m[1] * v.y + m[2] * v.z + m[3] * v.w;
	}

	constexpr Matrix4 operator*(const Matrix4& a, const Matrix4& b)
	{
		return {{a * b[0], a * b[1], a * b[2], a * b[3]}};
	}

	constexpr Matrix4 transpose(const Matrix4& m)
	{
		Matrix4 result;
		for (std::size_t c = 0; c < 4; ++c)
			for (std::size_t r = 0; r < 4; ++r)
				result[c][r] = m[r][c];
		return result;
	}

	// Affine transforms use w = 1 for points and w = 0 for directions.
	constexpr Vector3 transform_point(const Matrix4& m, Vector3 point)
	{
		const Vector4 v = m * Vector4{point.x, point.y, point.z, 1};
		return {v.x, v.y, v.z};
	}

	constexpr Vector3 transform_direction(const Matrix4& m, Vector3 direction)
	{
		const Vector4 v = m * Vector4{direction.x, direction.y, direction.z, 0};
		return {v.x, v.y, v.z};
	}
} // namespace olivia
