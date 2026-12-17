#pragma once

#include "olivia/result.hpp"

namespace olivia
{
	struct Application
	{
		void* user_data = nullptr;

		Result (*init)(void* user_data) = nullptr;
		void (*update)(void* user_data, double delta_seconds) = nullptr;
		void (*render)(void* user_data) = nullptr;
		void (*shutdown)(void* user_data) = nullptr;
	};

	Application create_application();

} // namespace olivia
