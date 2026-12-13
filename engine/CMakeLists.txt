project("olivia")

add_library(${PROJECT_NAME} STATIC)
add_library(olivia::olivia ALIAS ${PROJECT_NAME})

set_target_properties(${PROJECT_NAME} PROPERTIES 
	CXX_STANDARD 20
)

target_include_directories(${PROJECT_NAME} PUBLIC
	src
)


target_link_libraries(${PROJECT_NAME} PRIVATE
	SDL3::SDL3 
	volk::volk_headers
)

# CORE

target_sources(${PROJECT_NAME} PRIVATE
	"src/core/memory.cpp"
	"src/core/pool.cpp"
)

# TIME

target_sources(${PROJECT_NAME} PRIVATE
	"src/time/time.cpp"
)

# PLATFORM

target_sources(${PROJECT_NAME} PRIVATE
	"src/platform/init.cpp"
	"src/platform/events.cpp"
	"src/platform/accessors.cpp"
)

# GPU

target_sources(${PROJECT_NAME} PRIVATE
	"src/gpu/init.cpp"
	"src/gpu/swapchain.cpp"
	"src/gpu/frame.cpp"
	"src/gpu/commands.cpp"
	"src/gpu/resources.cpp"
)

# GRAPHICS

target_sources(${PROJECT_NAME} PRIVATE
	"src/graphics/init.cpp"
	"src/graphics/render.cpp"
)

# ENGINE

target_sources(${PROJECT_NAME} PRIVATE
	"src/engine/run.cpp"
	"src/engine/entrypoint.cpp"
)

