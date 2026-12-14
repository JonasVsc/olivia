#pragma once

#include "vector.hpp"

namespace olivia
{
	struct Quaternion
	{
		float x = 0, y = 0, z = 0, w = 1;

		static Quaternion from_axis_angle(Vector3 axis, float radians)
		{
			axis = normalize(axis);
			if (axis == Vector3{})
				return {};
			const Vector3 v = axis * std::sin(radians * 0.5f);
			return {v.x, v.y, v.z, std::cos(radians * 0.5f)};
		}

		constexpr bool operator==(const Quaternion&) const = default;
	};

	constexpr Quaternion conjugate(Quaternion q)
	{
		return {-q.x, -q.y, -q.z, q.w};
	}

	inline Quaternion normalize(Quaternion q)
	{
		const Vector4 v = normalize(Vector4{q.x, q.y, q.z, q.w});
		if (v == Vector4{})
			return {};
		return {v.x, v.y, v.z, v.w};
	}

	// The right-hand rotation is applied first.
	constexpr Quaternion operator*(Quaternion a, Quaternion b)
	{
		const Vector3 u{a.x, a.y, a.z};
		const Vector3 v{b.x, b.y, b.z};
		const Vector3 xyz = a.w * v + b.w * u + cross(u, v);
		return {xyz.x, xyz.y, xyz.z, a.w * b.w - dot(u, v)};
	}

	inline Vector3 rotate(Quaternion q, Vector3 v)
	{
		q = normalize(q);
		const Vector3 axis{q.x, q.y, q.z};
		const Vector3 t = 2.0f * cross(axis, v);
		return v + q.w * t + cross(axis, t);
	}
} // namespace olivia
