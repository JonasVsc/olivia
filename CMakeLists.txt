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

target_link_libraries(${PROJECT_NAME} PRIVATE
	scope_guard
	SDL3::SDL3 
	volk::volk_headers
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
	"src/gpu/frame.cpp"
)

# GRAPHICS

target_sources(${PROJECT_NAME} PRIVATE
	"src/graphics/init.cpp"
	"src/graphics/render.cpp"
)

# ENGINE

target_sources(${PROJECT_NAME} PRIVATE
	"src/engine/run.cpp"
)


# MAIN

target_sources(${PROJECT_NAME} PRIVATE
	"src/main.cpp"
)



