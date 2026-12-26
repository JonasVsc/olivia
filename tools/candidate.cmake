cmake_minimum_required(VERSION 3.28)
include("${CMAKE_CURRENT_LIST_DIR}/git.cmake")

# Invalidate earlier evidence even if the same pair now fails a check.
file(WRITE "${receipt}" "")
git(base rev-parse HEAD)
git(tree write-tree)
execute_process(COMMAND "${GIT_EXECUTABLE}" diff --cached --check COMMAND_ERROR_IS_FATAL ANY)

if(WIN32)
    set(temp "$ENV{TEMP}")
elseif(DEFINED ENV{TMPDIR})
    set(temp "$ENV{TMPDIR}")
else()
    set(temp /tmp)
endif()
if(NOT IS_ABSOLUTE "${temp}" OR NOT IS_DIRECTORY "${temp}")
    message(FATAL_ERROR "Expected an absolute temporary directory")
endif()
file(TO_CMAKE_PATH "${temp}" temp)
string(RANDOM LENGTH 20 nonce)
set(root "${temp}/olivia-${nonce}")
set(src "${root}/src")
file(MAKE_DIRECTORY "${src}")

# Use a private full index even in a sparse checkout. Keep Git overrides
# out of the build, tests and their own disposable repositories.
set(index "${CMAKE_COMMAND}" -E env "GIT_INDEX_FILE=${root}/index"
    "${GIT_EXECUTABLE}" -c core.sparseCheckout=false)
execute_process(COMMAND ${index} read-tree "${tree}" RESULT_VARIABLE status)
if(status STREQUAL "0")
    execute_process(COMMAND ${index} -c core.symlinks=true checkout-index --all "--prefix=${src}/"
        RESULT_VARIABLE status)
endif()
if(status STREQUAL "0")
    execute_process(COMMAND "${CMAKE_COMMAND}" -E env --unset=GIT_DIR --unset=GIT_WORK_TREE
        --unset=GIT_INDEX_FILE --unset=GIT_COMMON_DIR --unset=GIT_OBJECT_DIRECTORY
        --unset=GIT_ALTERNATE_OBJECT_DIRECTORIES --unset=OLIVIA_REVIEW
        "${CMAKE_COMMAND}" -P tools/check.cmake WORKING_DIRECTORY "${src}"
        RESULT_VARIABLE status)
endif()
file(REMOVE_RECURSE "${root}")
if(NOT status STREQUAL "0")
    message(FATAL_ERROR "Candidate checkout or tools/check.cmake failed (${status})")
endif()

git(head rev-parse HEAD)
git(staged write-tree)
if(NOT head STREQUAL base OR NOT staged STREQUAL tree)
    message(FATAL_ERROR "Base or staged tree changed during verification")
endif()
file(WRITE "${receipt}" "${base} ${tree}")
message(STATUS "Verified ${base} ${tree}")
