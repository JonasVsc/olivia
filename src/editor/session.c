#include "session.h"
#include "../graphics/graphics.h"

#include <stdlib.h>
#include <string.h>

static void reset(session *s) {
    memset(s->state, 0, s->api->size);
    s->api->start(s->state, s->x, s->y);
}

const olivia_pbr *session_surface(const session *s) {
    if (s->asset) {
        return s->asset->draw_count ? s->asset : NULL;
    }
    return s->api && s->api->abi == OLIVIA_PBR_ABI ?
           ((const olivia_pbr_api *)s->api)->surface : NULL;
}

const olivia_mesh *session_mesh(const session *s) {
    if (s->asset) {
        return &s->asset->mesh;
    }
    const olivia_pbr *surface = session_surface(s);
    if (surface) {
        return &surface->mesh;
    }
    return s->api && s->api->abi == OLIVIA_MESH_ABI ?
           ((const olivia_mesh_api *)s->api)->mesh : NULL;
}

asset_result session_replace_asset(session *s, const olivia_pbr *asset) {
    if (!s->asset || !asset || (s->asset->draw_count != 0) != (asset->draw_count != 0)) {
        return ASSET_FAILED;
    }
    if (asset->draw_count ? graphics_same_pbr(s->asset, asset) :
                            graphics_same_mesh(&s->asset->mesh, &asset->mesh)) {
        return ASSET_UNCHANGED;
    }
    if (!graphics_replace(&asset->mesh, asset->draw_count ? asset : NULL)) {
        return ASSET_FAILED;
    }
    s->asset = asset;
    return ASSET_READY;
}

session_result session_install(session *s, const olivia_api *api) {
    if (!api || api->abi < OLIVIA_ABI || api->abi > OLIVIA_ASSET_ABI ||
        (s->model && !s->asset) ||
        (api->abi == OLIVIA_ASSET_ABI) != (s->asset != NULL) ||
        !api->layout || !api->start || !api->frame ||
        !api->size || api->size > 16 * 1024 * 1024 || !api->alignment ||
        api->alignment > _Alignof(double) || (api->alignment & (api->alignment - 1)) ||
        api->size % api->alignment) {
        return SESSION_INVALID;
    }
    if (s->api && s->api->abi != api->abi) {
        return SESSION_REOPEN;
    }
    // Live assets stay with the host. Compare embedded data while both
    // modules are loaded. The renderer owns its own GPU copy.
    if (api->abi == OLIVIA_ASSET_ABI) {
        const uint32_t expected = s->asset->draw_count ? 20 : 16;
        if (((const olivia_asset_api *)api)->frame_floats != expected ||
            api->size < expected * sizeof(float)) {
            return SESSION_INVALID;
        }
    } else if (api->abi == OLIVIA_PBR_ABI) {
        const olivia_pbr *surface = ((const olivia_pbr_api *)api)->surface;
        if (api->size < 20 * sizeof(float) || !graphics_valid_pbr(surface)) {
            return SESSION_INVALID;
        }
        if (s->api && !graphics_same_pbr(session_surface(s), surface)) {
            return SESSION_REOPEN;
        }
    } else if (api->abi == OLIVIA_MESH_ABI) {
        const olivia_mesh *mesh = ((const olivia_mesh_api *)api)->mesh;
        if (!graphics_valid_mesh(mesh)) {
            return SESSION_INVALID;
        }
        if (s->api && !graphics_same_mesh(session_mesh(s), mesh)) {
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
    const input_sample idle = {0};
    const float *t = s->api->frame(s->state, s->playing ? elapsed_s : 0,
                                  s->playing ? keys : idle, width, height);
    if (s->model) {
        scene_draw(s->model, t, s->asset->draw_count != 0, s->draw);
        return s->draw;
    }
    if (s->playing || s->api->abi != OLIVIA_ABI || !width || !height || mouse.toggle) {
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
