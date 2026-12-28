#include "graphics.h"

#include <math.h>

bool graphics_valid_mesh(const olivia_mesh *mesh) {
    if (!mesh || !mesh->positions || !mesh->indices ||
        !mesh->vertex_count || mesh->vertex_count > UINT16_MAX ||
        !mesh->index_count || mesh->index_count % 3 ||
        mesh->index_count > UINT32_MAX / sizeof(uint16_t)) {
        return false;
    }
    for (size_t i = 0; i < mesh->vertex_count * 3; ++i) {
        if (!isfinite(mesh->positions[i])) {
            return false;
        }
    }
    for (size_t i = 0; i < mesh->index_count; ++i) {
        if (mesh->indices[i] >= mesh->vertex_count) {
            return false;
        }
    }
    return true;
}
