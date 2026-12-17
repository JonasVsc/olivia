#include "log.hpp"

#include <cstdio>

namespace olivia
{
	static const char* print_lvl(LogLevel lvl) noexcept
	{
		switch (lvl)
		{
		case olivia::LogLevel::Trace:
			return "Trace";
		case olivia::LogLevel::Debug:
			return "Debug";
		case olivia::LogLevel::Info:
			return "Info";
		case olivia::LogLevel::Error:
			return "Error";
		case olivia::LogLevel::Fatal:
			return "Fatal";
		default:
			return "Unknown";
		}
	}

	void log(LogLevel lvl, const char* message) noexcept
	{
		std::fprintf(stdout, "[%s] %s\n", print_lvl(lvl), message);
	}
}
