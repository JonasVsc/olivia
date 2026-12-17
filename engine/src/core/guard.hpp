#pragma once

#include <olivia/result.hpp>

#define guard(expr)                                                                                                                                              \
	do                                                                                                                                                         \
	{                                                                                                                                                          \
		const auto result = (expr);                                                                                                                            \
		if (result != olivia::Success)                                                                                                                         \
			return result;                                                                                                                                     \
	} while (0)
