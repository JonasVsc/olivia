#include "graphics.h"

#include <math.h>
#include <string.h>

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

static bool valid_texture(const olivia_texture *texture) {
    uint32_t w = texture->width;
    uint32_t h = texture->height;
    if (!texture->pixels || texture->srgb > 1 ||
        !w || !h || w > OLIVIA_MAX_DIMENSION || h > OLIVIA_MAX_DIMENSION ||
        (w & (w - 1)) || (h & (h - 1))) {
        return false;
    }
    // A base level alone or the complete chain down to 1 x 1.
    uint32_t bytes = 4 * w * h;
    uint32_t levels = 1;
    if (texture->levels != 1) {
        while (w > 1 || h > 1) {
            w = w > 1 ? w / 2 : 1;
            h = h > 1 ? h / 2 : 1;
            bytes += 4 * w * h;
            ++levels;
        }
    }
    return texture->levels == levels && texture->size_bytes == bytes;
}

static bool valid_map(const olivia_pbr *surface, uint32_t index, uint32_t srgb) {
    return index == UINT32_MAX ||
           (index < surface->texture_count && surface->textures[index].srgb == srgb);
}

static bool valid_factor(float x) {
    return x >= 0 && x <= 1;
}

bool graphics_valid_pbr(const olivia_pbr *surface) {
    if (!surface || !surface->normal_uv || !surface->draws ||
        !surface->draw_count || surface->draw_count > OLIVIA_MAX_DRAWS ||
        surface->texture_count > OLIVIA_MAX_TEXTURES || (surface->texture_count && !surface->textures) ||
        surface->mesh.index_count > OLIVIA_MAX_INDICES || !graphics_valid_mesh(&surface->mesh)) {
        return false;
    }
    for (size_t i = 0; i < surface->mesh.vertex_count; ++i) {
        const float *v = &surface->normal_uv[5 * i];
        // Squaring any finite binary32 component fits a double.
        const double x = v[0], y = v[1], z = v[2];
        const double length2 = x * x + y * y + z * z;
        if (!(length2 >= 0.99 * 0.99 && length2 <= 1.01 * 1.01) ||
            !isfinite(v[3]) || !isfinite(v[4])) {
            return false;
        }
    }
    size_t remaining = OLIVIA_MAX_TEXEL_BYTES;
    for (size_t i = 0; i < surface->texture_count; ++i) {
        const olivia_texture *texture = &surface->textures[i];
        if (texture->size_bytes > remaining || !valid_texture(texture)) {
            return false;
        }
        remaining -= texture->size_bytes;
    }
    uint32_t next = 0;
    for (size_t i = 0; i < surface->draw_count; ++i) {
        const olivia_draw *draw = &surface->draws[i];
        if (draw->first_index != next || !draw->index_count || draw->index_count % 3 ||
            draw->index_count > surface->mesh.index_count - next ||
            !valid_map(surface, draw->base_texture, 1) || !valid_map(surface, draw->mr_texture, 0) ||
            !valid_factor(draw->metallic) || !valid_factor(draw->roughness) ||
            !valid_factor(draw->base_color[0]) || !valid_factor(draw->base_color[1]) ||
            !valid_factor(draw->base_color[2]) || draw->base_color[3] != 1) {
            return false;
        }
        next += draw->index_count;
    }
    return next == surface->mesh.index_count;
}

bool graphics_same_mesh(const olivia_mesh *a, const olivia_mesh *b) {
    return a->vertex_count == b->vertex_count && a->index_count == b->index_count &&
           !memcmp(a->positions, b->positions, a->vertex_count * 3 * sizeof(float)) &&
           !memcmp(a->indices, b->indices, a->index_count * sizeof(uint16_t));
}

bool graphics_same_pbr(const olivia_pbr *a, const olivia_pbr *b) {
    // Draw descriptors have no padding or pointers. Compare texels separately
    // so a new module can supply identical contents at different addresses.
    static_assert(sizeof(olivia_draw) == 4 * sizeof(uint32_t) + 6 * sizeof(float));
    if (a->draw_count != b->draw_count || a->texture_count != b->texture_count ||
        !graphics_same_mesh(&a->mesh, &b->mesh) ||
        memcmp(a->normal_uv, b->normal_uv, a->mesh.vertex_count * 5 * sizeof(float)) ||
        memcmp(a->draws, b->draws, a->draw_count * sizeof(olivia_draw))) {
        return false;
    }
    for (size_t i = 0; i < a->texture_count; ++i) {
        const olivia_texture *x = &a->textures[i];
        const olivia_texture *y = &b->textures[i];
        if (x->width != y->width || x->height != y->height || x->levels != y->levels ||
            x->srgb != y->srgb || x->size_bytes != y->size_bytes ||
            memcmp(x->pixels, y->pixels, x->size_bytes)) {
            return false;
        }
    }
    return true;
}
