add_executable(olivia_sandbox src/game.cpp)
target_link_libraries(olivia_sandbox PRIVATE olivia::olivia)

if(WIN32 AND TARGET SDL3::SDL3-shared)
    add_custom_command(TARGET olivia_sandbox POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_RUNTIME_DLLS:olivia_sandbox> $<TARGET_FILE_DIR:olivia_sandbox>
        COMMAND_EXPAND_LISTS
        VERBATIM
    )
endif()
