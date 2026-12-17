#pragma once

#include <cstdint>

namespace olivia
{
	enum class LogLevel : uint8_t
	{
		Trace,
		Debug,
		Info,
		Error,
		Fatal
	};

	void log(LogLevel lvl, const char* message) noexcept;
}
