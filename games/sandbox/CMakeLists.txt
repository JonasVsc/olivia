project("olivia_sandbox")

add_executable(${PROJECT_NAME} "src/game.cpp")

target_link_libraries(${PROJECT_NAME} PRIVATE olivia::olivia)

set_target_properties(${PROJECT_NAME} PROPERTIES CXX_STANDARD 20)