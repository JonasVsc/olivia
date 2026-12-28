include("${OLIVIA_ROOT}/cmake/Olivia.cmake")
olivia_add_game(SOURCES "${CMAKE_CURRENT_LIST_DIR}/game.c"
                HEADERS "${CMAKE_CURRENT_LIST_DIR}/game.h"
                TEST "${CMAKE_CURRENT_LIST_DIR}/test_game.c"
                WASM_TEST "${CMAKE_CURRENT_LIST_DIR}/wasm.mjs")
