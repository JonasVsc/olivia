#pragma once

#include <cstdint>

namespace olivia
{
	enum Result : uint8_t;

	struct Platform_T;
	using Platform = Platform_T*;

	struct Window_T;
	using Window = Window_T*;

	struct WindowCreateInfo
	{
		const char* title;
		uint32_t width;
		uint32_t height;
	};

} // namespace olivia

namespace olivia::platform
{
	Result init(Platform* platform);

	void quit(Platform platform);

	void poll_events(Platform platform);

	Result create_window(Platform platform, const WindowCreateInfo& create_info, Window* window);

	void destroy_window(Platform platform, Window window);

	bool window_should_close(Window window);

	void* window_get_handle(Window window);

} // namespace olivia::platform