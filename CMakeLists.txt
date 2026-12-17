cmake_minimum_required(VERSION 4.0)
project("olivia")

add_subdirectory(thirdparty)

set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

add_subdirectory(engine)
add_subdirectory(games)

