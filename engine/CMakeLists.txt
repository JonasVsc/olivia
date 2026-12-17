add_library(olivia STATIC
    "src/engine/entrypoint.cpp"
    "src/core/log.cpp"
    "src/engine/run.cpp"
    "src/gpu/init.cpp"
    "src/gpu/frame.cpp"
    "src/platform/init.cpp"
    "src/platform/events.cpp"
    "src/platform/accessors.cpp"
    "src/graphics/init.cpp"
    "src/graphics/render.cpp"
    "src/time/time.cpp"
)
add_library(olivia::olivia ALIAS olivia)

target_compile_features(olivia PUBLIC cxx_std_20)
target_include_directories(olivia PUBLIC include PRIVATE src)
target_link_libraries(olivia PRIVATE SDL3::SDL3 volk::volk)
