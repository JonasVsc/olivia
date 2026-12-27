cmake_minimum_required(VERSION 3.24)
get_filename_component(root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)
find_program(c23 NAMES clang cc REQUIRED)
set(ENV{CC} "${c23}")
set(ENV{PYTHONUTF8} "1")

function(check)
    execute_process(COMMAND "${Python3_EXECUTABLE}" -Werror ${ARGV}
                    WORKING_DIRECTORY "${root}" COMMAND_ERROR_IS_FATAL ANY)
endfunction()

check(-m compileall -q -f olivia olivia_cli.py tests)
check(-m olivia validate)
check(-m unittest discover -v)
