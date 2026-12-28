cmake_minimum_required(VERSION 3.21)
project(Olivia LANGUAGES C)

include(CTest)
find_program(slangc slangc HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin" REQUIRED)
set(shader "${CMAKE_CURRENT_SOURCE_DIR}/src/graphics/triangle.slang")

function(olivia_c23 target)
    target_compile_features(${target} PRIVATE c_std_23)
    set_target_properties(${target} PROPERTIES C_EXTENSIONS OFF)
    if(CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        target_compile_options(${target} PRIVATE /W4)
    elseif(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endfunction()

add_library(olivia_game OBJECT src/engine.c examples/minimal_game/game.c)
olivia_c23(olivia_game)
target_include_directories(olivia_game PUBLIC src examples/minimal_game)

add_executable(olivia)
olivia_c23(olivia)
target_link_libraries(olivia PRIVATE olivia_game)

if(CMAKE_SYSTEM_PROCESSOR STREQUAL "wasm32")
    target_sources(olivia PRIVATE src/platform/web.c)
    target_link_options(olivia PRIVATE -nostdlib -Wl,--no-entry,--export=frame,--export-memory)
    set_target_properties(olivia PROPERTIES SUFFIX ".wasm")
    add_custom_command(OUTPUT triangle.wgsl
        COMMAND "${slangc}" "${shader}" -target wgsl -DWEBGPU=1 -o triangle.wgsl
        DEPENDS "${shader}" "${slangc}" VERBATIM)
    add_custom_command(OUTPUT index.html
        COMMAND "${CMAKE_COMMAND}" "-Dtemplate=${CMAKE_CURRENT_SOURCE_DIR}/src/platform/web.html.in"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/web.cmake"
        DEPENDS triangle.wgsl src/platform/web.html.in cmake/web.cmake VERBATIM)
    target_sources(olivia PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/index.html")
    if(BUILD_TESTING)
        find_program(node node REQUIRED)
        add_test(NAME olivia_wasm COMMAND "${node}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/wasm.mjs"
                 $<TARGET_FILE:olivia>)
    endif()
elseif(WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(Vulkan REQUIRED)
    add_custom_command(OUTPUT triangle_spv.h
        COMMAND "${slangc}" "${shader}" -target spirv -profile spirv_1_5
                -fvk-use-entrypoint-name -source-embed-style u32 -source-embed-name triangle_spv
                -o triangle_spv.tmp.h
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different triangle_spv.tmp.h triangle_spv.h
        DEPENDS "${shader}" "${slangc}" BYPRODUCTS triangle_spv.tmp.h VERBATIM)
    target_sources(olivia PRIVATE src/main.c src/graphics/vulkan.c
                   "${CMAKE_CURRENT_BINARY_DIR}/triangle_spv.h")
    target_include_directories(olivia PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(olivia PRIVATE Vulkan::Vulkan)
    if(WIN32)
        target_sources(olivia PRIVATE src/platform/windows.c)
        target_link_libraries(olivia PRIVATE user32)
    else()
        find_package(X11 REQUIRED)
        target_sources(olivia PRIVATE src/platform/linux.c)
        target_link_libraries(olivia PRIVATE X11::X11)
    endif()
    option(OLIVIA_BENCHMARK "Replay a timed desktop session and exit" OFF)
    if(OLIVIA_BENCHMARK)
        target_sources(olivia PRIVATE benchmarks/benchmark.c)
        target_include_directories(olivia PRIVATE benchmarks)
        target_compile_definitions(olivia PRIVATE OLIVIA_BENCHMARK=1)
    endif()
    if(BUILD_TESTING)
        add_executable(test_game tests/game.c)
        olivia_c23(test_game)
        target_link_libraries(test_game PRIVATE olivia_game)
        add_test(NAME olivia_game COMMAND test_game)
    endif()
else()
    message(FATAL_ERROR "Olivia supports Windows, Linux/X11 and wasm32.")
endif()
