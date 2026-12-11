#pragma once

#include <scope_guard.hpp>

#define DEFER_JOIN_IMPL(a, b) a##b
#define DEFER_JOIN(a, b) DEFER_JOIN_IMPL(a, b)

#define defer_named(name, ...) auto name = sg::make_scope_guard([&]() noexcept { __VA_ARGS__; })

#define defer(...) auto DEFER_JOIN(_defer_, __COUNTER__) = sg::make_scope_guard([&]() noexcept { __VA_ARGS__; })

