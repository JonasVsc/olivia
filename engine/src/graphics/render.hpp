#pragma once

#include "core/types.hpp"

namespace olivia::graphics
{
	// Each call clears the target and consumes the queued draws for this pass.
	Result render();

	void discard_draws();
}
