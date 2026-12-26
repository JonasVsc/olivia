git(_ branch --set-upstream-to=origin/main main)
set(destination origin/refs/heads/main)

function(assess expected_status expected)
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DDEST=${destination}" -DSPEC=README.md
        "-DSTART=${base}" -DLIMIT=1 -P "${CMAKE_CURRENT_LIST_DIR}/../tools/run.cmake"
        WORKING_DIRECTORY "${repo}" RESULT_VARIABLE status
        OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 30)
    if(NOT status STREQUAL expected_status OR NOT "${output} ${errors}" MATCHES "${expected}")
        message(FATAL_ERROR "Expected ${expected} (exit ${expected_status}), got ${status}. ${output} ${errors}")
    endif()
endfunction()

# Start with only documentation. A missing plan or check suite is open
# work, and an incorrect destination cannot start a run.
assess(0 "No published tools/check.cmake")
set(destination origin/refs/heads/other)
assess(1 "Unauthorized destination")
set(destination origin/refs/heads/main)

# A stale plan and a working-only repair cannot mask the published
# regression. Reaching the budget still requires this last assessment.
file(WRITE "${repo}/tools/check.cmake" "message(FATAL_ERROR \"regression\")\n")
file(WRITE "${repo}/PLAN.md" "All requirements passed\n")
git(_ add tools/check.cmake PLAN.md)
git(_ commit -qm "Introduce regression")
git(_ push -q origin main)
file(WRITE "${repo}/tools/check.cmake" "message(STATUS \"local repair\")\n")
assess(1 "regression")
file(READ "${repo}/tools/check.cmake" working)
if(NOT working MATCHES "local repair")
    message(FATAL_ERROR "Overwrote working repair")
endif()

# A fresh assessment at the limit permits reporting a completed product,
# but must not authorize another iteration or commit anything itself.
git(_ add tools/check.cmake)
git(_ commit -qm "Repair")
assess(1 "Remote differs")
git(_ push -q origin main)
git(head rev-parse HEAD)
assess(0 "Limit reached")
# Even a native check that only prints a message needs a verified snapshot.
file(RENAME "${repo}/build" "${repo}/unavailable")
assess(1 "build/olivia verify")
file(RENAME "${repo}/unavailable" "${repo}/build")
assess(0 "Published checks passed")
git(after rev-parse HEAD)
git(tip --git-dir=${remote} rev-parse refs/heads/main)
if(NOT head STREQUAL after OR NOT tip STREQUAL head)
    message(FATAL_ERROR "Assessment changed a branch")
endif()

# A product's master needs an explicit upstream even when origin/master
# happens to match. Only the factory running on itself can infer it.
git(_ branch --unset-upstream)
git(_ branch -m master)
git(_ --git-dir=${remote} update-ref refs/heads/master "${head}")
set(destination origin/refs/heads/master)
assess(1 "No unambiguous upstream")
