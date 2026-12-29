#ifndef OLIVIA_SCENE_H
#define OLIVIA_SCENE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { SCENE_MAX_NODES = 8, SCENE_MAX_BYTES = 48 + 40 * SCENE_MAX_NODES };

typedef struct scene_transform {
    float position[3]; // Meters.
    float scale;
} scene_transform;

typedef struct scene_node {
    uint32_t id, parent; // Zero parent marks the root.
    char name[16];
    scene_transform local, world;
} scene_node;

// Own all storage. Keep nodes in file order, identified by ID, not index.
// Use scene_edit to keep the derived world transforms current.
typedef struct scene {
    char asset[32];
    uint32_t mesh; // ID of the sole mesh leaf.
    size_t count;
    scene_node nodes[SCENE_MAX_NODES];
} scene;

// Borrow disjoint buffers and the expected asset name for this call. Pass
// null during discovery to accept any valid asset name and return it in out.
// Return a static error on failure, leaving out unchanged, or null on success.
[[nodiscard]] const char *scene_decode(scene *out, const unsigned char *bytes,
                                       size_t length, const char *asset);
// Encode a valid scene in a separate buffer. Return the number of bytes.
[[nodiscard]] size_t scene_encode(const scene *s, unsigned char bytes[SCENE_MAX_BYTES]);

// Borrow a decoded scene. The result aliases s until the next edit, or
// is null for an unknown ID. Reparenting alone preserves the local values.
const scene_node *scene_find(const scene *s, uint32_t id);
bool scene_can_parent(const scene *s, uint32_t id, uint32_t parent);
// Reject invalid IDs, hierarchy or transforms without changing any node.
[[nodiscard]] bool scene_edit(scene *s, uint32_t id, uint32_t parent, scene_transform local);

// Borrow a valid scene and camera. Write 16 floats (20 for PBR) into
// separate caller-owned storage, leaving the game's camera untouched.
void scene_draw(const scene *s, const float *camera, bool pbr, float out[20]);

#endif
