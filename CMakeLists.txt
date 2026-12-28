cmake_minimum_required(VERSION 3.21)
project(Olivia LANGUAGES C)

add_executable(olivia src/main.c)
target_compile_features(olivia PRIVATE c_std_23)
set_target_properties(olivia PROPERTIES C_EXTENSIONS OFF)

if(CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    target_compile_options(olivia PRIVATE /W4)
elseif(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(olivia PRIVATE -Wall -Wextra)
endif()

include(CTest)
if(BUILD_TESTING)
    add_test(NAME olivia_startup COMMAND olivia)
endif()
