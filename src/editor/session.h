#ifndef OLIVIA_SESSION_H
#define OLIVIA_SESSION_H

#include "olivia.h"
#include "../platform/platform.h"

typedef struct session {
    const olivia_api *api;
    void *state;
    float x, y, offset_x, offset_y;
    bool playing, selected, dragging;
} session;

typedef enum session_result {
    SESSION_INVALID, SESSION_REOPEN, SESSION_RESTART, SESSION_READY
} session_result;

// Begin with a zeroed session. On success keep the API loaded until replaced
// or closed. Failure leaves the session and its borrowed API unchanged.
[[nodiscard]] session_result session_install(session *s, const olivia_api *api);
// Borrow until the next successful install or close. Null for triangles.
const olivia_mesh *session_mesh(const session *s);
// Same lifetime as session_mesh. Null unless the module supplies materials.
const olivia_pbr *session_surface(const session *s);
void session_close(session *s);
const float *session_frame(session *s, viewport_input mouse, input_sample keys,
                           double elapsed_s, uint32_t width, uint32_t height);
#endif
