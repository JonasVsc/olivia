set(ENV{GIT_NO_REPLACE_OBJECTS} 1)
find_package(Git REQUIRED QUIET)
set(git_directory "${CMAKE_CURRENT_BINARY_DIR}")

function(git output)
    execute_process(COMMAND "${GIT_EXECUTABLE}" ${ARGN}
        WORKING_DIRECTORY "${git_directory}"
        OUTPUT_VARIABLE result OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY)
    set("${output}" "${result}" PARENT_SCOPE)
endfunction()

git(receipt rev-parse --git-path olivia-verified)
