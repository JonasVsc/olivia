# Run the factory entry point against the same isolated checkout and remote
# as the individual hook tests. A failed operation must explain the blocker.
set(publisher "${CMAKE_CURRENT_LIST_DIR}/../tools/publish.cmake")
function(publish expected)
    execute_process(COMMAND "${CMAKE_COMMAND}" ${ARGN}
        -P "${publisher}"
        WORKING_DIRECTORY "${repo}" RESULT_VARIABLE status
        OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 30)
    if(expected STREQUAL "success")
        if(NOT status STREQUAL "0")
            message(FATAL_ERROR "Publication failed. ${errors} ${output}")
        endif()
    elseif(NOT status MATCHES "^[1-9][0-9]*$" OR NOT errors MATCHES "${expected}")
        message(FATAL_ERROR "Expected ${expected}, got ${status}. ${errors} ${output}")
    endif()
endfunction()

function(expect_local_and_remote local_commit remote_commit)
    git(head rev-parse HEAD)
    git(tip --git-dir=${remote} rev-parse refs/heads/main)
    git(index write-tree)
    if(NOT head STREQUAL local_commit OR NOT tip STREQUAL remote_commit OR
       NOT index STREQUAL staged)
        message(FATAL_ERROR "Unexpected HEAD ${head}, remote ${tip}, or index ${index}")
    endif()
endfunction()

git(_ branch --set-upstream-to=origin/main main)
# Normalize CMake's native newlines just as a text checkout does on Windows.
git(_ config core.autocrlf input)

function(verify_candidate expected)
    execute_process(COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_LIST_DIR}/../tools/candidate.cmake"
        WORKING_DIRECTORY "${repo}" RESULT_VARIABLE status
        OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 30)
    git(head rev-parse HEAD)
    git(index write-tree)
    if(expected STREQUAL "success")
        if(NOT status STREQUAL "0" OR NOT output MATCHES "Verified ${head} ${index}")
            message(FATAL_ERROR "Expected the verified pair. ${errors} ${output}")
        endif()
    elseif(NOT status MATCHES "^[1-9][0-9]*$" OR NOT "${errors} ${output}" MATCHES "${expected}")
        message(FATAL_ERROR "Expected ${expected}, got ${status}. ${errors} ${output}")
    endif()
endfunction()

# Missing checks must fail by name even in a clean checkout.
verify_candidate("tools/check[.]cmake")

# A working-only fix makes the check pass locally. The staged check must
# still fail by name without changing either branch, the index or the fix.
file(WRITE "${repo}/tools/check.cmake" [=[
execute_process(COMMAND "${CMAKE_COMMAND}" -S . -B out -G Ninja COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CMAKE_COMMAND}" --build out COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir out --no-tests=error
    --output-on-failure COMMAND_ERROR_IS_FATAL ANY)
]=])
file(WRITE "${repo}/CMakeLists.txt" [=[
cmake_minimum_required(VERSION 3.28)
project(example NONE)
enable_testing()
add_test(NAME staged_regression COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_SOURCE_DIR}/test.cmake")
]=])
file(WRITE "${repo}/test.cmake" "message(FATAL_ERROR \"staged failure\")\n")
git(_ add tools/check.cmake CMakeLists.txt test.cmake)
git(staged write-tree)
file(WRITE "${repo}/test.cmake" "message(STATUS \"repaired\")\n")
file(SHA256 "${repo}/test.cmake" repair)
execute_process(COMMAND "${CMAKE_COMMAND}" -P tools/check.cmake
    WORKING_DIRECTORY "${repo}" COMMAND_ERROR_IS_FATAL ANY)
publish("Missing or stale verification" "-DMESSAGE=test: candidate"
    "-DREVIEW=APPROVED ${base} ${staged}")
verify_candidate("staged_regression")
expect_local_and_remote("${base}" "${base}")
file(SHA256 "${repo}/test.cmake" after)
if(NOT repair STREQUAL after)
    message(FATAL_ERROR "Verification changed the working repair")
endif()
git(_ add test.cmake)
file(WRITE "${repo}/PLAN.md" "Reviewed handoff\n")
git(_ add PLAN.md)
git(staged write-tree)
set(message "-DMESSAGE=docs: update handoff")
set(review "-DREVIEW=APPROVED ${base} ${staged}")

# A missing or negative verdict and a stale base cannot authorize even a
# valid staged tree. Neither branch nor the index may move.
publish("Independent review required" "${message}")
publish("Independent review required" "${message}" "-DREVIEW=CHANGES REQUESTED ${base} ${staged}")
publish("does not match" "${message}" "-DREVIEW=APPROVED ${staged} ${staged}")
expect_local_and_remote("${base}" "${base}")

# Native tests ignore documentation. A working-only guide must not satisfy
# a staged link or leave any receipt usable until we verify again.
verify_candidate("success")
file(WRITE "${repo}/quickstart.md" "[Guide](guide.md)\n")
file(WRITE "${repo}/guide.md" "# Guide\n")
git(_ add quickstart.md)
verify_candidate("quickstart[.]md:1: missing target 'guide[.]md'")
file(READ "${repo}/.git/olivia-verified" evidence)
if(NOT evidence STREQUAL "")
    message(FATAL_ERROR "Broken documentation retained verification evidence")
endif()
git(_ add guide.md)
verify_candidate("success")
git(_ restore --staged --worktree quickstart.md guide.md)
expect_local_and_remote("${base}" "${base}")

# An absent prerequisite must fail by name even if native tests pass.
file(RENAME "${repo}/build" "${repo}/unavailable")
verify_candidate("build/olivia verify")
file(RENAME "${repo}/unavailable" "${repo}/build")
verify_candidate("success")

# Git normally skips missing hooks. Losing either check must prevent even
# the local commit so an incomplete checkout cannot silently publish.
file(RENAME "${repo}/.githooks/pre-push" "${repo}/disabled")
publish("Missing publication hook pre-push" "${message}" "${review}")
expect_local_and_remote("${base}" "${base}")
file(RENAME "${repo}/disabled" "${repo}/.githooks/pre-push")

# Verification still has veto power when the pair matches the review.
file(WRITE "${repo}/draft.md" "[Missing](lost.md)\n")
publish("missing target" "${message}" "${review}")
expect_local_and_remote("${base}" "${base}")
file(REMOVE "${repo}/draft.md")

# A valid edit after approval invalidates that review. A fresh approval
# covers exactly the new tree and permits a single commit and push.
file(APPEND "${repo}/PLAN.md" "Revised after review\n")
git(_ add PLAN.md)
git(staged write-tree)
publish("does not match" "${message}" "${review}")
expect_local_and_remote("${base}" "${base}")
set(review "-DREVIEW=APPROVED ${base} ${staged}")
publish("Missing or stale verification" "${message}" "${review}")
expect_local_and_remote("${base}" "${base}")
verify_candidate("success")
publish("success" "${message}" "${review}")
git(published rev-parse HEAD)
git(pair show -s "--format=%P %T" HEAD)
if(NOT pair STREQUAL "${base} ${staged}")
    message(FATAL_ERROR "Published a different parent or tree")
endif()
expect_local_and_remote("${published}" "${published}")

# With no destination on main, retain exactly one local commit. A retry
# must prove its parent and tree again and never create another commit.
git(_ branch --unset-upstream)
file(APPEND "${repo}/PLAN.md" "Next iteration\n")
git(_ add PLAN.md)
git(staged write-tree)
set(retry "-DREVIEW=APPROVED ${published} ${staged}")
verify_candidate("success")
publish("No unambiguous upstream" "${message}" "${retry}")
git(local rev-parse HEAD)
if(local STREQUAL published)
    message(FATAL_ERROR "Expected a local commit awaiting a push")
endif()
expect_local_and_remote("${local}" "${published}")
git(_ branch --set-upstream-to=origin/main main)
publish("does not match" -DPUSH_ONLY=ON "${review}")
expect_local_and_remote("${local}" "${published}")
publish("success" -DPUSH_ONLY=ON "${retry}")
expect_local_and_remote("${local}" "${local}")

# Lose the upstream after review, then restart without any chat history.
# Only the original authorized destination may receive the stored verdict's
# commit. A second resume must not create or publish anything else.
git(_ branch --unset-upstream)
file(APPEND "${repo}/PLAN.md" "Recover from disk\n")
git(_ add PLAN.md)
git(staged write-tree)
verify_candidate("success")
set(destination -DDEST=origin/refs/heads/main)
publish("No unambiguous upstream" "${message}" "-DREVIEW=APPROVED ${local} ${staged}" "${destination}")
git(pending rev-parse HEAD)
expect_local_and_remote("${pending}" "${local}")
git(_ branch --set-upstream-to=origin/main main)
publish("No matching pending review" -DRESUME=ON -DDEST=origin/refs/heads/other)
expect_local_and_remote("${pending}" "${local}")
publish("success" -DRESUME=ON "${destination}")
publish("No matching pending review" -DRESUME=ON "${destination}")
set(local "${pending}")
expect_local_and_remote("${local}" "${local}")

# A separate product loses its upstream after assessment. Even if the
# requested destination matches, only Olivia itself may use the fallback.
git(_ branch --unset-upstream)
git(_ branch -m master)
git(_ --git-dir=${remote} update-ref refs/heads/master "${local}")
file(APPEND "${repo}/PLAN.md" "Master handoff\n")
git(_ add PLAN.md)
git(staged write-tree)
set(fallback "-DREVIEW=APPROVED ${local} ${staged}")
verify_candidate("success")
publish("No unambiguous upstream" "${message}" "${fallback}" -DDEST=origin/refs/heads/master)
git(master rev-parse HEAD)
git(tip --git-dir=${remote} rev-parse refs/heads/master)
if(master STREQUAL local OR NOT tip STREQUAL local)
    message(FATAL_ERROR "Used Olivia fallback for a different product")
endif()

# Run from Olivia's tools in its own checkout. The master fallback still
# cannot push an earlier unpublished commit over a different remote tip.
file(COPY "${CMAKE_CURRENT_LIST_DIR}/../tools" DESTINATION "${repo}" PATTERN "check.cmake" EXCLUDE)
set(publisher "${repo}/tools/publish.cmake")
git(_ --git-dir=${remote} update-ref refs/heads/master "${published}")
publish("Remote tip is not the reviewed base" -DPUSH_ONLY=ON "${fallback}")
git(tip --git-dir=${remote} rev-parse refs/heads/master)
if(NOT tip STREQUAL published)
    message(FATAL_ERROR "Advanced master over an unrelated commit")
endif()
git(_ --git-dir=${remote} update-ref refs/heads/master "${local}")

# Even with a matching origin/master, an explicitly configured but unmapped
# upstream or multiple merge branches must not select that fallback.
git(_ remote add -t other alternate "${root}/alternate.git")
git(_ config branch.master.remote alternate)
git(_ config branch.master.merge refs/heads/master)
publish("No unambiguous upstream" -DPUSH_ONLY=ON "${fallback}")
git(_ config branch.master.remote origin)
git(_ config --add branch.master.merge refs/heads/main)
publish("No unambiguous upstream" -DPUSH_ONLY=ON "${fallback}")
git(tip --git-dir=${remote} rev-parse refs/heads/master)
if(NOT tip STREQUAL local)
    message(FATAL_ERROR "Ambiguous configuration published to origin/master")
endif()
git(_ config --unset-all branch.master.merge)
git(_ config --unset-all branch.master.remote)
publish("success" -DPUSH_ONLY=ON "${fallback}")
git(tip --git-dir=${remote} rev-parse refs/heads/master)
if(NOT tip STREQUAL master)
    message(FATAL_ERROR "Failed to publish the approved commit to master")
endif()
expect_local_and_remote("${master}" "${local}")
