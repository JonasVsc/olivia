# scope_guard

add_subdirectory(scope_guard)

# SDL

set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)

add_subdirectory(SDL)

# Volk

set(VOLK_INSTALL OFF CACHE BOOL "" FORCE)

add_subdirectory(volk)