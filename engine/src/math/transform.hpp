#pragma once

#include "matrix.hpp"
#include "quaternion.hpp"

namespace olivia
{
	struct Transform
	{
		Vector3 position{};
		Quaternion rotation{};
		Vector3 scale{1, 1, 1};

		// T * R * S. Each basis column carries its own scale.
		Matrix4 to_matrix() const
		{
			const auto [x, y, z, w] = normalize(rotation);
			Matrix4 m;
			m[0] = Vector4{1 - 2 * (y * y + z * z), 2 * (x * y + w * z), 2 * (x * z - w * y), 0} * scale.x;
			m[1] = Vector4{2 * (x * y - w * z), 1 - 2 * (x * x + z * z), 2 * (y * z + w * x), 0} * scale.y;
			m[2] = Vector4{2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x * x + y * y), 0} * scale.z;
			m[3] = {position.x, position.y, position.z, 1};
			return m;
		}
	};
} // namespace olivia
