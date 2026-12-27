git(_ branch --set-upstream-to=origin/main main)
set(destination origin/refs/heads/main)

function(assess expected_status expected)
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DDEST=${destination}" -DSPEC=README.md
        "-DSTART=${base}" -DLIMIT=1 ${ARGN} -P "${CMAKE_CURRENT_LIST_DIR}/../tools/run.cmake"
        WORKING_DIRECTORY "${repo}" RESULT_VARIABLE status
        OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 30)
    if(NOT status STREQUAL expected_status OR NOT "${output} ${errors}" MATCHES "${expected}")
        message(FATAL_ERROR "Expected ${expected} (exit ${expected_status}), got ${status}. ${output} ${errors}")
    endif()
    set(observed "${output} ${errors}" PARENT_SCOPE)
endfunction()

# Start with only documentation. A missing plan or check suite is open
# work, and an incorrect destination cannot start a run.
assess(0 "No published tools/check.cmake")
assess(0 "No published PLAN.md" -DCONTEXT=plan -USPEC)
assess(1 "Supply SPEC" -DCONTEXT=spec -USPEC)
assess(1 "CONTEXT" -DCONTEXT=unknown)
set(destination origin/refs/heads/other)
assess(1 "Unauthorized destination")
set(destination origin/refs/heads/main)

# With no product work yet, one publication in the other repository consumes
# the whole budget. Unpublished work must instead prompt reconciliation.
set(peer "${root}/other")
git(_ clone -q --bare "${remote}" "${root}/other.git")
git(_ clone -q "${root}/other.git" "${peer}")
set(paired "-DPEER=${peer}" "-DPEER_START=${base}" "-DPEER_DEST=${destination}")
file(WRITE "${peer}/plan.txt" "Other work\n")
git(_ -C "${peer}" add plan.txt)
git(_ -C "${peer}" -c user.name=Test -c user.email=test@example.invalid commit -qm "Change")
assess(1 "Remote differs" ${paired})
git(_ -C "${peer}" push -q origin main)
assess(0 "iterations 1/1" ${paired})
assess(0 "Limit reached" ${paired})

# A partial pairing, wrong destination or self-reference cannot establish
# the remaining budget. The peer's start is always explicit on restart.
assess(1 "PEER_START" "-DPEER=${peer}")
assess(1 "Supply START" ${paired} -USTART)
assess(1 "Unauthorized destination" ${paired} -DPEER_DEST=origin/refs/heads/other)
assess(1 "separate" ${paired} "-DPEER=${repo}")
assess(1 "full starting" ${paired} -DPEER_START=wrong)

# A stale plan and a working-only repair cannot mask the published
# regression. Reaching the budget still requires this last assessment.
file(WRITE "${repo}/tools/check.cmake" "message(FATAL_ERROR \"regression\")\n")
file(APPEND "${repo}/README.md" "SPEC_MARKER\n")
file(WRITE "${repo}/PLAN.md" "PLAN_MARKER All requirements passed\n")
git(_ add tools/check.cmake PLAN.md README.md)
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
# Reassessment reports both histories, even after exhausting the budget.
assess(0 "iterations 3/1" ${paired})

# Selection controls document output only. Use the published copy even if
# the working handoff differs and count both histories with every selection.
file(WRITE "${repo}/PLAN.md" "LOCAL_MARKER\n")
foreach(mode IN ITEMS status spec plan)
    assess(0 "iterations 3/1" ${paired} "-DCONTEXT=${mode}")
    if(observed MATCHES "LOCAL_MARKER" OR
       (mode STREQUAL "spec" AND NOT observed MATCHES "SPEC_MARKER") OR
       (mode STREQUAL "plan" AND NOT observed MATCHES "PLAN_MARKER") OR
       (NOT mode STREQUAL "spec" AND observed MATCHES "SPEC_MARKER") OR
       (NOT mode STREQUAL "plan" AND observed MATCHES "PLAN_MARKER"))
        message(FATAL_ERROR "Wrong context for ${mode}. ${observed}")
    endif()
endforeach()
assess(0 "Published checks passed" -USPEC)
if(observed MATCHES "SPEC_MARKER|PLAN_MARKER|LOCAL_MARKER")
    message(FATAL_ERROR "Default assessment leaked a document. ${observed}")
endif()
assess(1 "absent.md" -DCONTEXT=spec -DSPEC=absent.md)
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
