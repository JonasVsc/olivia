project("olivia")

add_library(${PROJECT_NAME} STATIC)
add_library(olivia::olivia ALIAS ${PROJECT_NAME})

target_compile_features(${PROJECT_NAME} PUBLIC cxx_std_20)

target_include_directories(${PROJECT_NAME} PUBLIC
	src
)


target_link_libraries(${PROJECT_NAME} PRIVATE
	SDL3::SDL3 
	volk::volk
	GPUOpen::VulkanMemoryAllocator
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
	"src/gpu/buffer.cpp"
	"src/gpu/pipeline_layout.cpp"
	"src/gpu/pipeline.cpp"
	"src/gpu/vma.cpp"
)

# GRAPHICS

target_sources(${PROJECT_NAME} PRIVATE
	"src/graphics/init.cpp"
	"src/graphics/camera.cpp"
	"src/graphics/update.cpp"
	"src/graphics/render.cpp"
)

# ENGINE

target_sources(${PROJECT_NAME} PRIVATE
	"src/engine/run.cpp"
	"src/engine/entrypoint.cpp"
)

