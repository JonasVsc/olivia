#pragma once

namespace olivia::platform
{
	bool init();

	void quit();

	void notify_window_create();
	void notify_window_destroy();

} // namespace olivia::platform