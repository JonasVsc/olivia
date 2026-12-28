#include "olivia.h"

// One instance per canvas. JavaScript borrows the same transform each frame.
const float *frame(double elapsed_s, unsigned held, unsigned pressed, uint32_t width, uint32_t height) {
    return olivia_frame(elapsed_s, (input_sample){held, pressed}, width, height);
}

#ifdef OLIVIA_MESH_GAME
// Return offsets into immutable, statically linked storage.
const float *positions(void) {
    return olivia_geometry.positions;
}

const uint16_t *indices(void) {
    return olivia_geometry.indices;
}

uint32_t vertex_count(void) {
    return olivia_geometry.vertex_count;
}

uint32_t index_count(void) {
    return olivia_geometry.index_count;
}
#endif
