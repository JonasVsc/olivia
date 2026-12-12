#pragma once

#include <cstdint>
#include <iostream>
#include <format>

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

	constexpr const char* print_lvl(LogLevel lvl)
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

	template <typename... Args> void log(LogLevel lvl, const std::format_string<Args...> fmt, Args&&... args)
	{
		std::cout << std::format("[{}] ", print_lvl(lvl)) << std::format(fmt, std::forward<Args>(args)...) << '\n';
	}

} // namespace olivia::log