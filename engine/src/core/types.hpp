#pragma once

#include <cstddef>
#include <cstdint>

namespace olivia
{
	enum Result : uint8_t
	{
		Success = 0,
		Error = 1,
		SkipFrame = 2
	};
}