cmake_minimum_required(VERSION 3.28)

# Give each invocation a fresh working tree without a Git index.
string(RANDOM LENGTH 12 nonce)
set(root "${CMAKE_CURRENT_BINARY_DIR}/verify-${nonce}")
file(MAKE_DIRECTORY "${root}")

function(verify expected_status expected_errors)
    execute_process(COMMAND "${OLIVIA}" verify WORKING_DIRECTORY "${root}"
        RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE errors
        ENCODING UTF-8 TIMEOUT 10)
    if(NOT "${status}" STREQUAL "${expected_status}" OR
       (NOT "${errors}" STREQUAL "${expected_errors}" AND
        NOT (ARGC EQUAL 3 AND "${errors}" STREQUAL "${ARGV2}")))
        message(FATAL_ERROR "Expected exit ${expected_status} with [${expected_errors}]. Got ${status} with [${errors}] and [${output}] in ${root}")
    endif()
endfunction()

if(SCENARIO STREQUAL "guide")
    # Deleting the guide breaks both links. Restoring it clears both errors.
    # Authors need feedback on their current edits before they stage anything.
    set(guide "## Run checks\n[Home](../README.md)\n[This section](#run-checks)\n")
    file(WRITE "${root}/README.md" [=[# Olivia
[Run checks](docs/guide.md#run-checks)
[Guide](docs/guide.md)
]=])
    file(WRITE "${root}/docs/guide.md" "${guide}")
    verify(0 "")

    # A rename breaks both fragment links but leaves the file-only link
    # intact. Directory enumeration may visit either source file first.
    string(REPLACE "## Run checks" "## Run tests" renamed "${guide}")
    file(WRITE "${root}/docs/guide.md" "${renamed}")
    set(cross "README.md:2: missing heading 'docs/guide.md#run-checks'\n")
    set(local "docs/guide.md:3: missing heading '#run-checks'\n")
    verify(1 "${cross}${local}Verification failed.\n" "${local}${cross}Verification failed.\n")
    file(WRITE "${root}/docs/guide.md" "${guide}")
    verify(0 "")

    file(REMOVE "${root}/docs/guide.md")
    verify(1 [=[README.md:2: missing target 'docs/guide.md#run-checks'
README.md:3: missing target 'docs/guide.md'
Verification failed.
]=])
    file(WRITE "${root}/docs/guide.md" "${guide}")
    verify(0 "")

    # A duplicate gets a numbered anchor only while that heading exists.
    file(APPEND "${root}/docs/guide.md" "## Run checks\n[Second](#run-checks-1)\n")
    verify(0 "")
    file(WRITE "${root}/docs/guide.md" "${guide}[Second](#run-checks-1)\n")
    verify(1 "docs/guide.md:4: missing heading '#run-checks-1'\nVerification failed.\n")
elseif(SCENARIO STREQUAL "headings")
    # Forward references use visible text, including formatted labels and
    # code. Whitespace, punctuation and UTF-8 casing affect the anchor.
    # A literal numeric suffix reserves that name before later duplicates.
    file(WRITE "${root}/notes.md" [=[[Forward](#run-fast_tests-now)
[Unicode](#caf%C3%A9-straße)
[Second](#step-2) [Nested](#step-1-1)
[External file](/other/guide.md?view=1#outside)
[No fragment](#) [Asset](asset.svg#shape) [Directory](dir.md#section)
###### **Run**  [fast_tests](#step) &amp; `now!` ###
> ## CAFÉ — Straße
# Step
# Step-1
# Step
# Step-1
]=])
    file(WRITE "${root}/other/guide.md" "# Outside\n[Out of scope](missing)\n")
    # On case-insensitive filesystems this spelling resolves to guide.md.
    # On other systems create the target so both cases test heading lookup.
    if(NOT EXISTS "${root}/other/guide.MD")
        file(WRITE "${root}/other/guide.MD" "# Outside\n")
    endif()
    file(WRITE "${root}/asset.svg" "")
    file(MAKE_DIRECTORY "${root}/dir.md")
    verify(0 "")

    # Neither examples nor other heading syntaxes create anchors. Report
    # all missing fragments, including images and links outside scan scope.
    file(WRITE "${root}/notes.md" [=[Underlined
----------

~~~
# Fenced
~~~

    # Indented

####### Seven
[One](#underlined)
[Two](#fenced)
[Three](#indented)
[Four](#seven)
![Five](other/guide.md#lost)
[Six](#bad&amp;name)
]=])
    file(APPEND "${root}/notes.md" "#\tTabbed\n[Seven](#tabbed)\n[Eight](other/guide.MD#lost)\n")
    verify(1 [=[notes.md:11: missing heading '#underlined'
notes.md:12: missing heading '#fenced'
notes.md:13: missing heading '#indented'
notes.md:14: missing heading '#seven'
notes.md:15: missing heading 'other/guide.md#lost'
notes.md:16: missing heading '#bad&amp;name'
notes.md:18: missing heading '#tabbed'
notes.md:19: missing heading 'other/guide.MD#lost'
Verification failed.
]=])
elseif(SCENARIO STREQUAL "paths")
    # Nested guides can link to directories and UTF-8 assets by relative or
    # root paths. Only the missing image should fail, so unrelated Markdown
    # outside the documentation scope cannot block an iteration.
    file(WRITE "${root}/Home.md" "# Home\n[Docs](docs/)\n")
    file(WRITE "${root}/assets/café image.png" "")
    file(WRITE "${root}/other/ignored.md" "[Outside scope](missing)")
    file(WRITE "${root}/docs/深入/guide.md" [=[# Guide
[Home](/Home.md)
[Relative](../../Home.md?view=1#home)
![Encoded](/assets/caf%C3%A9%20image.png)
![Local](<../../assets/café image.png> "example")
[Parent](../)
]=])
    verify(0 "")
    file(APPEND "${root}/docs/深入/guide.md" "![Lost](missing.png)\n")
    verify(1 "docs/深入/guide.md:7: missing target 'missing.png'\nVerification failed.\n")
elseif(SCENARIO STREQUAL "syntax")
    # Ignore code examples and external URLs. Report both broken local links
    # as written so authors can find the exact destinations in the source.
    file(WRITE "${root}/notes.md" [=[`[Example](bad.md)`

~~~markdown
![Example](bad.png)
~~~

[Web](https://example.invalid/) [Mail](mailto:user@example.invalid)
[Share](//example.invalid/file) [Other](custom+scheme:example)
]=])
    verify(0 "")
    file(APPEND "${root}/notes.md" "É [link](a&amp;b.md \"title\") ![alt](<bad image.png>)\n")
    verify(1 [=[notes.md:9: missing target 'a&amp;b.md'
notes.md:9: missing target 'bad image.png'
Verification failed.
]=])
elseif(SCENARIO STREQUAL "positions")
    # A UTF-8 BOM, wrapped links, and link-like text in titles can distort
    # parser offsets. Each error should point to the opening line and actual
    # destination so authors can locate the broken link.
    string(ASCII 239 187 191 bom)
    file(WRITE "${root}/notes.md" "${bom}[bad](x)\n")
    file(APPEND "${root}/notes.md" [=[

[broken
label](multi.md)

[other](
missing.md
)
[foo](bad.md)

[example](absent.md "a ](b) text")
]=])
    verify(1 [=[notes.md:1: missing target 'x'
notes.md:3: missing target 'multi.md'
notes.md:6: missing target 'missing.md'
notes.md:9: missing target 'bad.md'
notes.md:11: missing target 'absent.md'
Verification failed.
]=])
elseif(SCENARIO STREQUAL "boundaries")
    # Reject repository escapes even when encoded. A trailing slash on a file
    # or an encoded null byte must also fail so malformed paths cannot pass
    # by matching an existing file name.
    file(WRITE "${root}/README.md" [=[[Outside](../)
[Encoded](%2E%2E%2F)
[Root escape](/../)
[File as directory](README.md/)
[Null byte](README.md%00.txt)
]=])
    verify(1 [=[README.md:1: path outside repository '../'
README.md:2: path outside repository '%2E%2E%2F'
README.md:3: path outside repository '/../'
README.md:4: expected directory 'README.md/'
README.md:5: invalid local path 'README.md%00.txt'
Verification failed.
]=])
else()
    message(FATAL_ERROR "Unknown scenario ${SCENARIO}")
endif()

file(REMOVE_RECURSE "${root}")
