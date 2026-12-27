cmake_minimum_required(VERSION 3.28)

# Keep each run independent of Olivia's own index and product documentation.
string(RANDOM LENGTH 12 nonce)
set(root "${CMAKE_CURRENT_BINARY_DIR}/context-${nonce}")
set(index "")
foreach(i RANGE 1 8)
    string(APPEND index "${i}. [Path ${i}](docs/${i}.md) Handle task ${i}.\n")
    file(WRITE "${root}/docs/${i}.md" "# Guide\n")
endforeach()
set(entry "${root}/AGENTS.md")
set(first "${root}/docs/1.md")
set(second "${root}/docs/2.md")

function(context expected)
    execute_process(COMMAND "${OLIVIA}" context WORKING_DIRECTORY "${root}"
        RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 10)
    if(NOT status STREQUAL expected)
        message(FATAL_ERROR "Expected exit ${expected}, got ${status} in ${root}. ${errors} ${output}")
    endif()
    foreach(detail IN LISTS ARGN)
        string(FIND "${errors}" "${detail}" found)
        if(found EQUAL -1)
            message(FATAL_ERROR "Missing '${detail}' in [${errors}] in ${root}")
        endif()
    endforeach()
endfunction()

# Disjoint branches can extend outside docs/. Ordinary product links, external
# URLs, inline examples and fenced examples must never become guidance edges.
file(WRITE "${entry}" "${index}")
file(WRITE "${root}/README.md" "[One](README.md) [Again](docs/1.md)\n")
file(WRITE "${first}" [=[# Guide
[A](/other/a.md#one)
[B](b.md)
[`web`](https://example.invalid/) `[example](1.md)`

~~~
[example](1.md)
~~~
]=])
file(WRITE "${root}/other/a.md" "# One\n# Two\n")
file(WRITE "${root}/docs/b.md" "# Leaf\n")
context(0)

# An absent index, too few or too many alternatives, and a name without
# an explanation all leave the caller without a usable choice.
file(REMOVE "${entry}")
context(1 "AGENTS.md")
string(REGEX REPLACE "8\\. [^\n]*\n" "" seven "${index}")
file(WRITE "${entry}" "${seven}")
context(1 "expected 8" "found 7")
# Neither a continuation nor a sublist of item seven makes an eighth peer.
file(APPEND "${entry}" "\n   [Path 8](docs/8.md) Handle task 8.\n")
context(1 "AGENTS.md:9" "list item")
file(WRITE "${entry}" "${seven}   - [Path 8](docs/8.md) Handle task 8.\n")
context(1 "AGENTS.md:8" "list item")
file(WRITE "${root}/docs/9.md" "# Extra\n")
file(WRITE "${entry}" "${index}9. [Ninth](docs/9.md) Do more.\n")
context(1 "expected 8" "found 9")
# Whitespace, separators and invisible characters cannot describe a path.
foreach(empty IN ITEMS "  " "— &nbsp;" "&#x200B;" "&#x3164;" "&#x115F;" "&#x1160;" "&#xFFA0;")
    string(REPLACE "Handle task 4." "${empty}" blank "${index}")
    file(WRITE "${entry}" "${blank}")
    context(1 "AGENTS.md:4" "description")
    string(REPLACE "Path 4" "${empty}" blank "${index}")
    file(WRITE "${entry}" "${blank}")
    context(1 "AGENTS.md:4" "description")
endforeach()
string(REPLACE "docs/8.md" "./docs/1.md" repeated "${index}")
file(WRITE "${entry}" "${repeated}")
context(1 "duplicate" "AGENTS.md:1" "AGENTS.md:8")

# Visible text still counts through emphasis. A local non-Markdown asset
# adds no guidance edge even in the root document.
string(REPLACE "Path 4" "**Path 4**" styled "${index}")
string(REPLACE "Handle task 4." "**Handle** task 4." styled "${styled}")
string(REPLACE "[Path 5](docs/5.md)" "**[Path 5](docs/5.md)**" styled "${styled}")
string(REPLACE "[Path 6](docs/6.md) Handle task 6." "*[Path 6](docs/6.md) Handle task 6.*" styled "${styled}")
string(REPLACE "[Path 7](docs/7.md) Handle task 7." "[작업](docs/7.md) 변경 사항을 검토합니다." styled "${styled}")
file(WRITE "${entry}" "${styled}")
context(0)
file(WRITE "${root}/payload.txt" "Payload\n")
file(WRITE "${entry}" "${index}\n[Asset](payload.txt)\n")
context(0)
file(WRITE "${entry}" "${index}")

# A fragment alone and a back edge through a second guide are both cycles.
# Reference-style Markdown and relative aliases must not hide a cycle.
file(WRITE "${first}" "# Guide\n[Self](#guide)\n")
context(1 "cycle" "docs/1.md:2" "AGENTS.md:1")
file(WRITE "${first}" "[Visit](b.md)\n")
file(WRITE "${root}/docs/b.md" "# Leaf\n[Back][alias]\n\n[alias]: ../docs/1.md\n")
context(1 "cycle" "docs/b.md:2" "AGENTS.md:1")
file(WRITE "${root}/docs/b.md" "[Root](/AGENTS.md)\n")
context(1 "cycle" "docs/b.md:1" "AGENTS.md")

# A skipped branch still owns its targets globally. A link into another
# path and two different parents for a single leaf must identify both sites.
file(WRITE "${root}/docs/b.md" "[Other](2.md)\n")
context(1 "duplicate" "AGENTS.md:2" "docs/b.md:1")
file(WRITE "${root}/docs/b.md" "[Leaf](/other/a.md)\n")
file(APPEND "${first}" "[Same](../other/a.md)\n")
context(1 "duplicate" "docs/1.md:2" "docs/b.md:1")
file(WRITE "${first}" "[Leaf](/other/a.md#one)\n")
file(WRITE "${second}" "[Same](../other/./%61.md?view=2#two)\n")
context(1 "duplicate" "docs/1.md:1" "docs/2.md:1")

# Different spellings and headings on one page still name the same file.
file(WRITE "${second}" "")
file(APPEND "${first}" "[Same](/other/a.md#two)\n")
context(1 "duplicate" "docs/1.md:1" "docs/1.md:2")
if(EXISTS "${root}/other/A.MD")
    file(WRITE "${first}" "[Leaf](/other/a.md)\n")
    file(WRITE "${second}" "[Alias](/other/A.MD)\n")
    context(1 "duplicate" "docs/2.md:1" "docs/1.md:1")
    file(WRITE "${second}" "")
endif()

# File identity also covers hard links when the checkout supports them.
file(CREATE_LINK "${root}/other/a.md" "${root}/other/alias.md" RESULT result)
if(result STREQUAL "0")
    file(WRITE "${first}" "[Leaf](/other/a.md)\n")
    file(WRITE "${second}" "[Alias](/other/alias.md)\n")
    context(1 "duplicate" "docs/2.md:1" "docs/1.md:1")
    file(WRITE "${second}" "")
endif()

# A directory that looks like a Markdown guide cannot supply instructions.
file(MAKE_DIRECTORY "${root}/docs/empty.md")
file(WRITE "${first}" "[Directory](empty.md)\n")
context(1 "docs/1.md:1" "empty.md")

# A broken descendant beyond the ordinary documentation scan must fail.
# Rechecking after the repair must start with a fresh set of references.
file(WRITE "${first}" "[Leaf](/other/a.md)\n")
file(APPEND "${root}/other/a.md" "[Lost](gone.md)\n")
context(1 "other/a.md:3" "missing target" "gone.md")
file(WRITE "${root}/other/gone.md" "# Found\n")
context(0)
file(REMOVE_RECURSE "${root}")
