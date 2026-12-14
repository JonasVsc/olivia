#pragma once

#include "core/types.hpp"

#include <cstdint>

namespace olivia::platform
{
	// Physical key positions, independent of the keyboard layout.
	enum class Key : uint8_t
	{
		A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z, Count
	};

	struct Input
	{
		bool keys[static_cast<uint8_t>(Key::Count)]{};
		bool mouse_left = false;
		bool mouse_middle = false;
		bool mouse_right = false;

		// Accumulated since the previous poll. Positive Y points down.
		float mouse_dx = 0;
		float mouse_dy = 0;
		float scroll_y = 0;

		bool down(Key key) const
		{
			return key < Key::Count && keys[static_cast<uint8_t>(key)];
		}
	};

	const Input& input();

	// Hide the pointer for continuous motion. Restore its position when released.
	Result set_relative_mouse(bool enabled);

} // namespace olivia::platform
