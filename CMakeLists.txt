cmake_minimum_required(VERSION 4.0)
project("olivia")

add_subdirectory(thirdparty)

add_executable(${PROJECT_NAME})

set_target_properties(${PROJECT_NAME} PROPERTIES 
	CXX_STANDARD 20
)

target_include_directories(${PROJECT_NAME} PRIVATE
	src
)

target_sources(${PROJECT_NAME} PRIVATE
	src/main.cpp
)

# CORE

target_link_libraries(${PROJECT_NAME} PRIVATE
	scope_guard
)


# PLATFORM

target_sources(${PROJECT_NAME} PRIVATE
	src/platform/init.cpp
	src/platform/window.cpp
)

target_link_libraries(${PROJECT_NAME} PRIVATE
	SDL3::SDL3
)

# GPU

target_sources(${PROJECT_NAME} PRIVATE
	"src/gpu/instance.cpp"
	"src/gpu/surface.cpp"
	"src/gpu/device.cpp"
	"src/gpu/swapchain.cpp"
	
)

target_link_libraries(${PROJECT_NAME} PRIVATE
	volk::volk_headers
)

# GRAPHICS

target_sources(${PROJECT_NAME} PRIVATE
	"src/graphics/renderer.cpp"
)