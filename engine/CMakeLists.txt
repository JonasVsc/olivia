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
	"src/core/arena.cpp"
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
	"src/platform/input.cpp"
	"src/platform/accessors.cpp"
)

# GPU

target_sources(${PROJECT_NAME} PRIVATE
	"src/gpu/init.cpp"
	"src/gpu/swapchain.cpp"
	"src/gpu/frame.cpp"
	"src/gpu/commands.cpp"
	"src/gpu/depth.cpp"
	"src/gpu/buffer.cpp"
	"src/gpu/pipeline_layout.cpp"
	"src/gpu/pipeline.cpp"
	"src/gpu/vma.cpp"
)

# GRAPHICS

find_program(SLANGC_EXECUTABLE NAMES slangc HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin" REQUIRED)
set(mesh_shader "${CMAKE_CURRENT_BINARY_DIR}/mesh.spv")
add_custom_command(
	OUTPUT "${mesh_shader}.h"
	COMMAND "${SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/src/graphics/mesh.slang"
		-target spirv -profile spirv_1_5 -fvk-use-entrypoint-name
		-source-embed-style u32 -source-embed-name mesh_shader -o "${mesh_shader}"
	DEPENDS "src/graphics/mesh.slang"
	VERBATIM
)

set_source_files_properties("src/graphics/render.cpp" PROPERTIES
	INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}"
	OBJECT_DEPENDS "${mesh_shader}.h"
)
target_sources(${PROJECT_NAME} PRIVATE
	"${mesh_shader}.h"
	"src/graphics/init.cpp"
	"src/graphics/camera.cpp"
	"src/graphics/mesh.cpp"
	"src/graphics/primitive.cpp"
	"src/graphics/update.cpp"
	"src/graphics/render.cpp"
)

# ENGINE

target_sources(${PROJECT_NAME} PRIVATE
	"src/engine/run.cpp"
	"src/engine/entrypoint.cpp"
)

