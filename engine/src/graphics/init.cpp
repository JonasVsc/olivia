#include "init.hpp"
#include "context.hpp"

namespace olivia::graphics
{
	Context g_context{};

	Result init()
	{
		g_context = Context{};
		return Success;
	}

	void destroy()
	{

	}

} // namespace olivia::graphics
