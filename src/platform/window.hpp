#pragma once

#include <cstdint>

namespace olivia
{
	enum Result : uint8_t;

} // namespace olivia

namespace olivia::platform
{
	struct Window_T;
	using Window = Window_T*;

	struct WindowCreateInfo
	{
		const char* title;
		uint32_t width;
		uint32_t height;
	};

} // namespace olivia::platform

namespace olivia::platform::window
{
	Result create(const WindowCreateInfo& create_info, Window* window);

	void destroy(Window window);

	void poll_events(Window window);

	bool should_close(Window window);

	void* get_handle(Window window);

	bool get_size(Window window, int32_t* width, int32_t* height);

} // namespace olivia::platform::window