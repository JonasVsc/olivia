# MSBuild and Make may schedule this check repeatedly when the compiler
# preserves an older output timestamp. Record success separately, keeping
# the real output as the primary dependency so a missing file regenerates.
set(stamp "${output}.checked")
if(EXISTS "${output}" AND EXISTS "${stamp}")
    list(APPEND deps "${CMAKE_CURRENT_LIST_FILE}")
    set(current TRUE)
    foreach(dep IN LISTS deps)
        if(NOT EXISTS "${dep}" OR NOT "${stamp}" IS_NEWER_THAN "${dep}")
            set(current FALSE)
            break()
        endif()
    endforeach()
    if(current)
        return()
    endif()
endif()
# A second save during preparation belongs to the next build. Publish
# the start time only after the compiler successfully publishes its file.
file(TOUCH "${stamp}.tmp")
execute_process(COMMAND "${node}" "${compiler}" "${mode}" "${input}" "${output}"
                RESULT_VARIABLE result)
if(NOT result STREQUAL "0")
    file(REMOVE "${stamp}.tmp")
    message(FATAL_ERROR "Could not prepare ${input} (${result})")
endif()
file(RENAME "${stamp}.tmp" "${stamp}")
