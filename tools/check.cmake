cmake_minimum_required(VERSION 3.28)

function(check)
    message(STATUS "Checking ${ARGV}")
    execute_process(COMMAND ${ARGV} COMMAND_ERROR_IS_FATAL ANY)
endfunction()

if(DEFINED ENV{OLIVIA_CMARK})
    set(offline "-DFETCHCONTENT_SOURCE_DIR_CMARK=$ENV{OLIVIA_CMARK}")
endif()
check("${CMAKE_COMMAND}" -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
    -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ ${offline})
check("${CMAKE_COMMAND}" --build build)
check(build/olivia verify)
check(build/olivia context)
check("${CMAKE_CTEST_COMMAND}" --test-dir build --no-tests=error --output-on-failure -j 4)
set(sources src/main.c src/files.c src/markdown.c src/headings.c src/context.c)
check(clang-format --dry-run --Werror ${sources} src/verify.h)
check(clang-tidy -p build ${sources})
