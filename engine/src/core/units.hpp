#pragma once

#include <cstddef>

namespace olivia
{
	constexpr size_t kib(size_t n)
	{
		return n * 1024;
	}
	constexpr size_t mib(size_t n)
	{
		return kib(n) * 1024;
	}
	constexpr size_t gib(size_t n)
	{
		return mib(n) * 1024;
	}
}