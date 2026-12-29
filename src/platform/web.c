#include "olivia.h"

#ifdef OLIVIA_UI
#include "../ui/core.h"
#include "../ui/font.h"

static ui_context hud;
static ui_input events;
static const ui_provider *provider;

static_assert(offsetof(ui_output, quads) == 8);

const uint8_t *ui_atlas(void) {
    return (const uint8_t *)ui_font;
}

const ui_output *ui_data(void) {
    return &hud.output;
}

// Test builds export the same clipped hit region used by ui_route.
const ui_rect *ui_bounds(uint32_t id, uint32_t object) {
    const ui_item *item = ui_find(&hud, id, object);
    return item ? &item->clip : NULL;
}

// Retain the down position even when a move and up arrive in the same tick.
void ui_event(unsigned kind, int x, int y) {
    switch (kind) {
    case 1:
        events.x = x;
        events.y = y;
        events.moved = true;
        break;
    case 2:
        events.press_x = x;
        events.press_y = y;
        events.pressed = true;
        break;
    case 3:
        events.released = true;
        break;
    case 4:
        events.tab = true;
        break;
    case 5:
        events.enter = true;
        break;
    case 6:
        events = (ui_input){.cancel = true};
        break;
    }
}
#endif

#ifdef OLIVIA_SCENE_ASSET
#include "../scene.h"

extern const unsigned char scene_bytes[];
extern const size_t scene_length;
static scene model;
static const char *error;

// The page can read this static diagnostic if the first frame fails.
const char *scene_error(void) {
    return error;
}
#endif

// One instance per canvas. JavaScript borrows the same transform each frame.
const float *frame(double elapsed_s, unsigned held, unsigned pressed, uint32_t width, uint32_t height) {
#ifdef OLIVIA_SCENE_ASSET
    static float draw[20];
    if (!model.count) {
        error = scene_decode(&model, scene_bytes, scene_length, OLIVIA_SCENE_ASSET);
        if (error) {
            return NULL;
        }
    }
#endif
#ifdef OLIVIA_UI
    if (!provider) {
        const ui_provider *api = olivia_ui_query(OLIVIA_UI_ABI);
        if (ui_validate(api).reason || ui_load(&hud, api->screen).reason) {
            return NULL;
        }
        provider = api;
    }
    if (!ui_layout(&hud, width, height, 1)) {
        const ui_action action = ui_route(&hud, events);
        if (action.code) {
            provider->act(NULL, action);
        }
    }
    events = (ui_input){0};
#endif
    const float *camera = olivia_frame(elapsed_s, (input_sample){held, pressed}, width, height);
#ifdef OLIVIA_UI
    (void)ui_read(&hud, provider, NULL);
#endif
#ifdef OLIVIA_SCENE_ASSET
#ifdef OLIVIA_PBR
    scene_draw(&model, camera, true, draw);
#else
    scene_draw(&model, camera, false, draw);
#endif
    return draw;
#else
    return camera;
#endif
}

#ifdef OLIVIA_MESH_GAME
#ifdef OLIVIA_PBR
// The page views ten 32-bit words per draw and six per texture, including
// the final wasm32 byte offset. Never index past the static descriptors.
static_assert(sizeof(olivia_draw) == 40 && offsetof(olivia_draw, base_color) == 16);
static_assert(sizeof(olivia_texture) == 24 && offsetof(olivia_texture, pixels) == 20);

const float *normal_uv(void) {
    return olivia_surface.normal_uv;
}

uint32_t draw_count(void) {
    return olivia_surface.draw_count;
}

const olivia_draw *draw_range(uint32_t index) {
    return index < draw_count() ? &olivia_surface.draws[index] : NULL;
}

uint32_t texture_count(void) {
    return olivia_surface.texture_count;
}

const olivia_texture *texture_info(uint32_t index) {
    return index < texture_count() ? &olivia_surface.textures[index] : NULL;
}

static const olivia_mesh *geometry(void) {
    return &olivia_surface.mesh;
}
#else
static const olivia_mesh *geometry(void) {
    return &olivia_geometry;
}
#endif

// Return offsets into immutable, statically linked storage.
const float *positions(void) {
    return geometry()->positions;
}

const uint16_t *indices(void) {
    return geometry()->indices;
}

uint32_t vertex_count(void) {
    return geometry()->vertex_count;
}

uint32_t index_count(void) {
    return geometry()->index_count;
}
#endif
