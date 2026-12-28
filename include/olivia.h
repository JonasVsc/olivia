#ifndef OLIVIA_H
#define OLIVIA_H

#include "engine.h"
#include "input.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Packed xyz in meters (+Y up), followed by triangles in a separate array.
// Supply immutable, correctly aligned arrays for the lifetime of the game
// or module. Use 1..65535 vertices and a nonzero multiple of three indices
// whose byte count fits uint32_t. Positions must be finite, indices in range.
typedef struct olivia_mesh {
    const float *positions;
    const uint16_t *indices;
    uint32_t vertex_count;
    uint32_t index_count;
} olivia_mesh;

// Defined by a MESH source or generated for embedded MESH_ASSET data
// (embedded modules, tests and Wasm). Standalone desktop assets load at startup.
extern const olivia_mesh olivia_geometry;

enum {
    OLIVIA_MAX_DRAWS = 256, OLIVIA_MAX_TEXTURES = 256,
    OLIVIA_MAX_DIMENSION = 2048, OLIVIA_MAX_TEXEL_BYTES = 32 * 1024 * 1024,
    OLIVIA_MAX_INDICES = 1048576,
};

// Cover the index array in order with nonempty triangle ranges. Use
// zero-based texture indices or UINT32_MAX for white. Factors are linear
// in [0,1], alpha 1. Multiply roughness by green and metallic by blue.
typedef struct olivia_draw {
    uint32_t first_index, index_count, base_texture, mr_texture;
    float base_color[4], metallic, roughness;
} olivia_draw;

// Packed RGBA8 rows, top first, power-of-two dimensions. Supply level
// zero alone or every level down to 1x1, largest first. Use srgb = 1
// for base color and 0 for data. The byte limit covers all textures.
typedef struct olivia_texture {
    uint32_t width, height, levels, srgb, size_bytes;
    const uint8_t *pixels;
} olivia_texture;

// Same immutable lifetime as olivia_mesh. Provide a unit normal (xyz)
// and UV (upper-left origin) per vertex, at least one draw, and zero
// or more textures. The limits above apply to this layout only.
typedef struct olivia_pbr {
    olivia_mesh mesh;
    const float *normal_uv;
    const olivia_draw *draws;
    const olivia_texture *textures;
    uint32_t draw_count, texture_count;
} olivia_pbr;

// Embedded PBR assets define this symbol in place of olivia_geometry.
extern const olivia_pbr olivia_surface;

// Distribution entry point. Keep the address stable. Return four floats
// (triangle center and half-extents), sixteen (mesh view-projection in
// row order, depth 0..1) or twenty (PBR adds world-space eye xyz and 1).
// Read the values before the next call.
const float *olivia_frame(double elapsed_s, input_sample input, uint32_t width, uint32_t height);

enum { OLIVIA_ABI = 1, OLIVIA_MESH_ABI = 2, OLIVIA_PBR_ABI = 3, OLIVIA_ASSET_ABI = 4 };

// Native development modules borrow zeroed, host-owned storage. Keep only
// values in it. Bump layout for every incompatible change, even at equal size.
// Start at normalized travel coordinates [-1,1] for triangles or (0,0)
// for meshes. Frame returns the corresponding olivia_frame layout in state,
// valid until the next call or replacement. Never retain callbacks,
// start asynchronous work or transfer allocation ownership across this ABI.
typedef struct olivia_api {
    uint32_t abi;
    uint32_t layout;
    size_t size;
    size_t alignment;
    void (*start)(void *state, float x, float y);
    const float *(*frame)(void *state, double elapsed_s, input_sample input,
                          uint32_t width, uint32_t height);
} olivia_api;

// ABIs 2 and 3 return &descriptor.base. ABI 1 returns just an olivia_api.
typedef struct olivia_mesh_api {
    olivia_api base;
    const olivia_mesh *mesh;
} olivia_mesh_api;

typedef struct olivia_pbr_api {
    olivia_api base;
    const olivia_pbr *surface;
} olivia_pbr_api;

// LIVE_ASSET modules return &descriptor.base for ABI 4. The host owns the
// selected mesh and may replace it between frames without calling start.
// Declare 16 floats for a mesh or 20 for PBR, including the eye position.
typedef struct olivia_asset_api {
    olivia_api base;
    uint32_t frame_floats;
} olivia_asset_api;

typedef const olivia_api *(*olivia_query_fn)(uint32_t abi);

#ifdef OLIVIA_MODULE
#ifdef _WIN32
__declspec(dllexport)
#else
__attribute__((visibility("default")))
#endif
// Return immutable module storage until unload, or null on ABI mismatch.
const olivia_api *olivia_query(uint32_t abi);
#endif
#endif
