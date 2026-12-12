#pragma once

#include <utility>

namespace olivia
{
	template <typename F> struct ScopeGuard
	{
		F callback;
		bool active = true;

		explicit ScopeGuard(F f) : callback(std::move(f))
		{
		}

		ScopeGuard(const ScopeGuard&) = delete;
		ScopeGuard& operator=(const ScopeGuard&) = delete;

		~ScopeGuard() noexcept
		{
			if (active)
				callback();
		}

		void dismiss() noexcept
		{
			active = false;
		}
	};
}

#define DEFER_JOIN_IMPL(a, b) a##b
#define DEFER_JOIN(a, b) DEFER_JOIN_IMPL(a, b)

#define defer_named(name, ...) auto name = olivia::ScopeGuard([&]() noexcept { __VA_ARGS__; })

#define defer(...) defer_named(DEFER_JOIN(_defer_, __COUNTER__), __VA_ARGS__)