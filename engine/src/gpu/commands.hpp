#pragma once

namespace olivia::gpu
{
	struct RenderingInfo
	{
		float clear_color[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	};

	void begin_rendering(const RenderingInfo& info);

	void end_rendering();

} // namespace olivia::gpu
