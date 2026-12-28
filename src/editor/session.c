#include "session.h"
#include "../graphics/graphics.h"

#include <stdlib.h>
#include <string.h>

static void reset(session *s) {
    memset(s->state, 0, s->api->size);
    s->api->start(s->state, s->x, s->y);
}

const olivia_mesh *session_mesh(const session *s) {
    return s->api && s->api->abi == OLIVIA_MESH_ABI ?
           ((const olivia_mesh_api *)s->api)->mesh : NULL;
}

static bool same_mesh(const olivia_mesh *a, const olivia_mesh *b) {
    return a->vertex_count == b->vertex_count && a->index_count == b->index_count &&
           !memcmp(a->positions, b->positions, a->vertex_count * 3 * sizeof(float)) &&
           !memcmp(a->indices, b->indices, a->index_count * sizeof(uint16_t));
}

session_result session_install(session *s, const olivia_api *api) {
    if (!api || (api->abi != OLIVIA_ABI && api->abi != OLIVIA_MESH_ABI) ||
        !api->layout || !api->start || !api->frame ||
        !api->size || api->size > 16 * 1024 * 1024 || !api->alignment ||
        api->alignment > _Alignof(double) || (api->alignment & (api->alignment - 1)) ||
        api->size % api->alignment) {
        return SESSION_INVALID;
    }
    if (s->api && s->api->abi != api->abi) {
        return SESSION_REOPEN;
    }
    if (api->abi == OLIVIA_MESH_ABI) {
        const olivia_mesh *mesh = ((const olivia_mesh_api *)api)->mesh;
        if (!graphics_valid_mesh(mesh)) {
            return SESSION_INVALID;
        }
        // Compare while both modules are loaded. The renderer owns its copy.
        if (s->api && !same_mesh(session_mesh(s), mesh)) {
            return SESSION_REOPEN;
        }
    }
    if (s->playing) {
        if (s->api->layout != api->layout || s->api->size != api->size ||
            s->api->alignment != api->alignment) {
            return SESSION_RESTART;
        }
        s->api = api;
        return SESSION_READY;
    }

    void *storage = calloc(1, api->size);
    if (!storage) {
        return SESSION_INVALID;
    }
    free(s->state);
    s->state = storage;
    s->api = api;
    api->start(storage, s->x, s->y);
    return SESSION_READY;
}

void session_close(session *s) {
    free(s->state);
    *s = (session){0};
}

static float clamp(float x) {
    return x < -1 ? -1 : x > 1 ? 1 : x;
}

const float *session_frame(session *s, viewport_input mouse, input_sample keys,
                           double elapsed_s, uint32_t width, uint32_t height) {
    if (mouse.toggle) {
        s->playing = !s->playing;
        s->dragging = false;
        reset(s);
        elapsed_s = 0;
    }
    if (s->playing) {
        return s->api->frame(s->state, elapsed_s, keys, width, height);
    }

    const input_sample idle = {0};
    const float *t = s->api->frame(s->state, 0, idle, width, height);
    if (s->api->abi == OLIVIA_MESH_ABI || !width || !height || mouse.toggle) {
        return t;
    }
    if (mouse.pressed) {
        s->offset_x = 2.0f * mouse.press_x / width - 1 - t[0];
        s->offset_y = 1 - 2.0f * mouse.press_y / height - t[1];
        // Interpolate the triangle half-width from base to apex.
        const float half = t[2] * (1 - s->offset_y / t[3]) * 0.5f;
        s->selected = s->offset_y >= -t[3] && s->offset_y <= t[3] &&
                      s->offset_x >= -half && s->offset_x <= half;
        s->dragging = s->selected;
    }
    if (!mouse.held && !mouse.released) {
        s->dragging = false;
    }
    if (s->dragging) {
        s->x = clamp((2.0f * mouse.x / width - 1 - s->offset_x) / (1 - t[2]));
        s->y = clamp((1 - 2.0f * mouse.y / height - s->offset_y) / (1 - t[3]));
        s->dragging = mouse.held;
        reset(s);
        t = s->api->frame(s->state, 0, idle, width, height);
    }
    return t;
}
