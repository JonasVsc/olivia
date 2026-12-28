#include "olivia.h"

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
    const float *camera = olivia_frame(elapsed_s, (input_sample){held, pressed}, width, height);
#ifdef OLIVIA_PBR
    scene_draw(&model, camera, true, draw);
#else
    scene_draw(&model, camera, false, draw);
#endif
    return draw;
#else
    return olivia_frame(elapsed_s, (input_sample){held, pressed}, width, height);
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
