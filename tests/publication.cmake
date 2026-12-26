cmake_minimum_required(VERSION 3.28)

# Use a private checkout and a local bare remote. Never inherit the caller's
# repository, index, signing preferences or hooks.
foreach(var IN ITEMS GIT_DIR GIT_WORK_TREE GIT_INDEX_FILE GIT_COMMON_DIR
        GIT_OBJECT_DIRECTORY GIT_ALTERNATE_OBJECT_DIRECTORIES GIT_CONFIG_PARAMETERS
        GIT_CONFIG_COUNT GIT_TEMPLATE_DIR OLIVIA_REVIEW)
    unset(ENV{${var}})
endforeach()
string(RANDOM LENGTH 12 nonce)
set(root "${CMAKE_CURRENT_BINARY_DIR}/publication-${nonce}")
set(repo "${root}/checkout")
set(remote "${root}/remote.git")
file(MAKE_DIRECTORY "${repo}")
set(ENV{GIT_CONFIG_GLOBAL} "${root}/empty-config")
set(ENV{GIT_CONFIG_NOSYSTEM} 1)
set(ENV{GIT_ALLOW_PROTOCOL} file)

function(git output)
    execute_process(COMMAND "${GIT}" ${ARGN} WORKING_DIRECTORY "${repo}"
        OUTPUT_VARIABLE value OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY TIMEOUT 15)
    set("${output}" "${value}" PARENT_SCOPE)
endfunction()

function(expect_blocked reason)
    execute_process(COMMAND "${GIT}" ${ARGN} WORKING_DIRECTORY "${repo}"
        RESULT_VARIABLE status ERROR_VARIABLE errors TIMEOUT 15)
    git(head rev-parse HEAD)
    git(tip --git-dir=${remote} rev-parse refs/heads/main)
    git(index write-tree)
    string(FIND "${errors}" "${reason}" found)
    if(NOT status MATCHES "^[1-9][0-9]*$" OR found EQUAL -1 OR
       NOT head STREQUAL base OR NOT tip STREQUAL base OR NOT index STREQUAL staged)
        message(FATAL_ERROR "${ARGN} should have been blocked by ${reason}. "
            "Exit ${status}, HEAD ${head}, remote ${tip}, base ${base}, "
            "index ${index} (expected ${staged}). ${errors}")
    endif()
endfunction()

git(_ init -q -b main)
git(_ config user.name "Olivia Test")
git(_ config user.email "test@example.invalid")
git(_ init -q --bare -b main "${remote}")
git(_ remote add origin "${remote}")
file(WRITE "${repo}/README.md" "# Olivia\n")
file(WRITE "${repo}/docs/index.md" "[Home](../README.md#olivia)\n")
git(_ add README.md docs/index.md)
git(_ commit -qm "Initial documentation")
git(_ push -q origin main)
git(base rev-parse HEAD)
file(COPY "${CMAKE_CURRENT_LIST_DIR}/../.githooks" DESTINATION "${repo}")
git(_ config --local core.hooksPath .githooks)
file(COPY "${OLIVIA}" DESTINATION "${repo}/build")

if(ACTION STREQUAL "iteration" OR ACTION STREQUAL "run")
    include("${CMAKE_CURRENT_LIST_DIR}/${ACTION}.cmake")
    file(REMOVE_RECURSE "${root}")
    return()
endif()

# A valid edit to the handoff after review changes the approved tree.
# Even when the documentation passes, neither Git operation may publish it.
file(WRITE "${repo}/PLAN.md" "Reviewed handoff\n")
git(_ add PLAN.md)
git(reviewed write-tree)
set(ENV{OLIVIA_REVIEW} "APPROVED ${base} ${reviewed}")
file(APPEND "${repo}/PLAN.md" "Unreviewed change\n")
git(_ add PLAN.md)
git(staged write-tree)
if(ACTION STREQUAL "commit")
    expect_blocked("does not match the independent review" commit -m "Publish changed handoff")
else()
    git(changed commit-tree "${staged}" -p "${base}" -m "Changed handoff")
    expect_blocked("does not match the independent review" push origin "${changed}:refs/heads/main")

    # An identical tree on another parent lacks approval. Even fresh
    # approval for that pair cannot include an earlier unpublished commit.
    git(extra commit-tree "${reviewed}" -p "${changed}" -m "Different parent")
    expect_blocked("does not match the independent review" push origin "${extra}:refs/heads/main")
    set(ENV{OLIVIA_REVIEW} "APPROVED ${changed} ${reviewed}")
    expect_blocked("Remote tip is not the reviewed base" push origin "${extra}:refs/heads/main")
endif()
unset(ENV{OLIVIA_REVIEW})
git(_ restore --staged --worktree PLAN.md)

# Rename a linked heading, then restore only the working file. A local
# repair must not allow the staged rename or an existing bad commit through.
file(WRITE "${repo}/README.md" "# Overview\n")
git(_ add README.md)
git(staged write-tree)
git(_ restore --source=HEAD --worktree README.md)
set(heading "docs/index.md:1: missing heading '../README.md#olivia'")
if(ACTION STREQUAL "commit")
    expect_blocked("${heading}" commit -m "Rename heading")
else()
    git(renamed commit-tree "${staged}" -p "${base}" -m "Rename heading")
    git(_ restore --staged README.md)
    git(staged write-tree)
    expect_blocked("${heading}" push origin "${renamed}:refs/heads/main")
endif()

file(APPEND "${repo}/README.md" "[Guide](docs/guide.md)\n")
git(_ add README.md)
git(broken write-tree)
set(missing "README.md:2: missing target 'docs/guide.md'")
if(ACTION STREQUAL "commit")
    # A missing guide must prevent a commit. Even a local repair cannot
    # satisfy the staged link until the guide is actually included.
    set(staged "${broken}")
    expect_blocked("${missing}" commit -m "Link to guide")
    file(WRITE "${repo}/docs/guide.md" "# Guide\n")
    expect_blocked("${missing}" commit -m "Link to guide")
elseif(ACTION STREQUAL "push")
    # Simulate an existing bad commit without moving HEAD. A clean checkout
    # must not let that commit reach the remote via an explicit refspec.
    git(bad commit-tree "${broken}" -p "${base}" -m "Broken documentation")
    git(_ restore --staged --worktree README.md)
    git(staged write-tree)
    expect_blocked("${missing}" push origin "${bad}:refs/heads/main")
    file(APPEND "${repo}/README.md" "[Guide](docs/guide.md)\n")
    file(WRITE "${repo}/docs/guide.md" "# Guide\n")
else()
    message(FATAL_ERROR "Unknown publication action ${ACTION}")
endif()

# A valid candidate still cannot publish if current edits break a link
# or the verifier cannot run. Neither failure may change the index or refs.
git(_ add README.md docs/guide.md)
git(staged write-tree)
if(ACTION STREQUAL "commit")
    set(command commit -m "Add the guide")
else()
    git(good commit-tree "${staged}" -p "${base}" -m "Add the guide")
    set(command push origin "${good}:refs/heads/main")
    git(_ --git-dir=${remote} update-ref refs/heads/disposable "${base}")
endif()
file(WRITE "${repo}/draft.md" "[Missing](lost.md)\n")
expect_blocked("draft.md:1: missing target 'lost.md'" ${command})
if(ACTION STREQUAL "push")
    # A deletion has no outgoing tree, but a broken working link must
    # still block the push and leave the disposable branch intact.
    expect_blocked("draft.md:1: missing target 'lost.md'" push origin :refs/heads/disposable)
    git(saved --git-dir=${remote} rev-parse refs/heads/disposable)
    if(NOT saved STREQUAL base)
        message(FATAL_ERROR "Rejected deletion changed the remote branch")
    endif()
endif()
file(REMOVE "${repo}/draft.md")
if(ACTION STREQUAL "push")
    # After repair, a deletion must succeed without checking a null object.
    git(_ push -q origin :refs/heads/disposable)
    git(deleted --git-dir=${remote} for-each-ref refs/heads/disposable)
    if(deleted)
        message(FATAL_ERROR "The disposable branch still exists after deletion")
    endif()
endif()
file(RENAME "${repo}/build" "${repo}/unavailable")
expect_blocked("Cannot run build/olivia" ${command})
file(RENAME "${repo}/unavailable" "${repo}/build")

# After repair the same hooks must allow the exact staged tree through
# both operations. A blanket rejection would also be a bug.
git(_ commit -qm "Add the guide")
git(_ push -q origin main)
git(head rev-parse HEAD)
git(tree rev-parse "HEAD^{tree}")
git(tip --git-dir=${remote} rev-parse refs/heads/main)
if(head STREQUAL base OR NOT tree STREQUAL staged OR NOT tip STREQUAL head)
    message(FATAL_ERROR "The repaired tree was not published")
endif()
file(REMOVE_RECURSE "${root}")
