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
set(step "Isolated checkout")
set(index "${CMAKE_COMMAND}" -E env "GIT_INDEX_FILE=${root}/index"
    "${GIT_EXECUTABLE}" -c core.sparseCheckout=false)
execute_process(COMMAND ${index} read-tree "${tree}" RESULT_VARIABLE status)
if(status STREQUAL "0")
    execute_process(COMMAND ${index} -c core.symlinks=true checkout-index --all "--prefix=${src}/"
        RESULT_VARIABLE status)
endif()
# A product's native checks need not know about Olivia. Check the snapshot
# before generated files can supply a missing documentation target.
if(status STREQUAL "0")
    set(step "Isolated build/olivia verify")
    execute_process(COMMAND "${CMAKE_CURRENT_BINARY_DIR}/build/olivia" verify
        WORKING_DIRECTORY "${src}" RESULT_VARIABLE status)
endif()
if(status STREQUAL "0")
    set(step "Isolated tools/check.cmake")
    execute_process(COMMAND "${CMAKE_COMMAND}" -E env --unset=GIT_DIR --unset=GIT_WORK_TREE
        --unset=GIT_INDEX_FILE --unset=GIT_COMMON_DIR --unset=GIT_OBJECT_DIRECTORY
        --unset=GIT_ALTERNATE_OBJECT_DIRECTORIES --unset=OLIVIA_REVIEW
        "${CMAKE_COMMAND}" -P tools/check.cmake WORKING_DIRECTORY "${src}"
        RESULT_VARIABLE status)
endif()
file(REMOVE_RECURSE "${root}")
if(NOT status STREQUAL "0")
    message(FATAL_ERROR "${step} failed (${status})")
endif()
