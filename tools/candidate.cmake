cmake_minimum_required(VERSION 3.28)
include("${CMAKE_CURRENT_LIST_DIR}/git.cmake")

# Invalidate earlier evidence even if the same pair now fails a check.
file(WRITE "${receipt}" "")
git(base rev-parse HEAD)
git(tree write-tree)
execute_process(COMMAND "${GIT_EXECUTABLE}" diff --cached --check COMMAND_ERROR_IS_FATAL ANY)

include("${CMAKE_CURRENT_LIST_DIR}/checkout.cmake")

git(head rev-parse HEAD)
git(staged write-tree)
if(NOT head STREQUAL base OR NOT staged STREQUAL tree)
    message(FATAL_ERROR "Base or staged tree changed during verification")
endif()
file(WRITE "${receipt}" "${base} ${tree}")
message(STATUS "Verified ${base} ${tree}")
