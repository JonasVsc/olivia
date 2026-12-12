#include <olivia.hpp>

olivia::Result init(void* user_data)
{
	return olivia::Success;
}

void update(void* user_data, double delta_seconds)
{

}

void render(void* user_data)
{

}

void shutdown(void* user_data)
{

}

namespace olivia
{
	Application create_application()
	{
		return Application{
			.user_data = nullptr,
			.init = init,
			.update = update,
			.render = render,
			.shutdown = shutdown
		};
	}
}
