project("olivia_sandbox")

add_executable(${PROJECT_NAME}
	"src/game.cpp"
	"src/free_camera.cpp"
)

target_link_libraries(${PROJECT_NAME} PRIVATE olivia::olivia)

set_target_properties(${PROJECT_NAME} PROPERTIES CXX_STANDARD 20)

if(WIN32 AND TARGET SDL3::SDL3-shared)
	add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:SDL3::SDL3-shared>" "$<TARGET_FILE_DIR:${PROJECT_NAME}>"
		VERBATIM
	)
endif()
