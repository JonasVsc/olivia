# One header and up to eight records. Bound the read before producing C.
file(SIZE "${input}" size)
if(size LESS 48 OR size GREATER 368)
    message(FATAL_ERROR "${input}: Invalid scene length (${size} bytes)")
endif()
file(READ "${input}" bytes HEX)
string(REGEX REPLACE "(..)" "0x\\1," bytes "${bytes}")
file(CONFIGURE OUTPUT "${output}" CONTENT
"#include <stddef.h>
const unsigned char scene_bytes[] = {@bytes@};
const size_t scene_length = sizeof scene_bytes;
" @ONLY)
