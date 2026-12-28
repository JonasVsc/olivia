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
// (modules, tests and Wasm). Standalone desktop assets load at startup.
extern const olivia_mesh olivia_geometry;

// Distribution entry point. Keep the address stable. Return four floats
// (triangle center and half-extents) or sixteen (mesh view-projection in
// row order, depth 0..1). Read the values before the next call.
const float *olivia_frame(double elapsed_s, input_sample input, uint32_t width, uint32_t height);

enum { OLIVIA_ABI = 1, OLIVIA_MESH_ABI = 2 };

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

// ABI 2 returns &descriptor.base. ABI 1 returns just an olivia_api.
typedef struct olivia_mesh_api {
    olivia_api base;
    const olivia_mesh *mesh;
} olivia_mesh_api;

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
