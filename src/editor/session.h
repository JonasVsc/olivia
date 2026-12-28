#ifndef OLIVIA_SESSION_H
#define OLIVIA_SESSION_H

#include "olivia.h"
#include "../platform/platform.h"
#include "../scene.h"

typedef struct session {
    const olivia_api *api;
    // For ABI 4, supply a validated file's surface before initial install.
    // A zero draw count denotes a plain mesh. The caller owns this data.
    const olivia_pbr *asset;
    // Optional placement for a live asset. Borrow through session_close.
    scene *model;
    float draw[20];
    void *state;
    float x, y, offset_x, offset_y;
    bool playing, selected, dragging;
} session;

typedef enum session_result {
    SESSION_INVALID, SESSION_REOPEN, SESSION_RESTART, SESSION_READY
} session_result;

// Zero the remaining fields. On success keep the API loaded until replaced
// or closed. Failure leaves the session and its borrowed API unchanged.
[[nodiscard]] session_result session_install(session *s, const olivia_api *api);
typedef enum asset_result {
    ASSET_FAILED, ASSET_UNCHANGED, ASSET_READY
} asset_result;

// Between frames, try a validated surface. Only ASSET_READY changes the
// borrowed asset. Keep it alive until the next successful swap or close.
[[nodiscard]] asset_result session_replace_asset(session *s, const olivia_pbr *asset);
// Borrow until the next successful install, swap or close. Null for triangles.
const olivia_mesh *session_mesh(const session *s);
// Same lifetime as session_mesh. Null unless the scene has materials.
const olivia_pbr *session_surface(const session *s);
void session_close(session *s);
const float *session_frame(session *s, viewport_input mouse, input_sample keys,
                           double elapsed_s, uint32_t width, uint32_t height);
#endif
