#pragma once

#include <cstdint>

namespace olivia
{
	enum Result : std::uint8_t
	{
		Success = 0,
		Error = 1,
		SkipFrame = 2
	};
}
