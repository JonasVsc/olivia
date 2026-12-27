cmake_minimum_required(VERSION 3.28)
project(olivia LANGUAGES C CXX)

include(FetchContent)
include(CTest)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

function(add_markdown_parser)
    set(BUILD_SHARED_LIBS OFF)
    set(BUILD_TESTING OFF)
    FetchContent_Declare(cmark
        URL https://codeload.github.com/commonmark/cmark/tar.gz/refs/tags/0.31.2
        URL_HASH SHA256=f9bc5ca38bcb0b727f0056100fac4d743e768872e3bacec7746de28f5700d697
        SYSTEM EXCLUDE_FROM_ALL
    )
    FetchContent_MakeAvailable(cmark)
endfunction()

add_markdown_parser()
add_executable(olivia src/main.c src/markdown.c src/files.c src/headings.c src/context.c)
set_target_properties(olivia PROPERTIES
    C_STANDARD 23
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
)
target_compile_options(olivia PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(olivia PRIVATE cmark)
if(WIN32)
    target_link_libraries(olivia PRIVATE icu)
else()
    find_package(ICU REQUIRED COMPONENTS uc)
    target_link_libraries(olivia PRIVATE ICU::uc)
endif()

if(BUILD_TESTING)
    find_package(Git REQUIRED)
    add_test(NAME factory.context COMMAND "${CMAKE_COMMAND}"
        "-DOLIVIA=$<TARGET_FILE:olivia>" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/context.cmake")
    foreach(action IN ITEMS commit push iteration run)
        add_test(NAME factory.${action} COMMAND "${CMAKE_COMMAND}"
            "-DOLIVIA=$<TARGET_FILE:olivia>" "-DGIT=${GIT_EXECUTABLE}"
            "-DACTION=${action}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/publication.cmake")
    endforeach()
    foreach(scenario IN ITEMS guide headings paths syntax positions boundaries)
        add_test(NAME verify.${scenario} COMMAND "${CMAKE_COMMAND}"
            "-DOLIVIA=$<TARGET_FILE:olivia>" "-DSCENARIO=${scenario}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/verify.cmake")
    endforeach()
endif()
