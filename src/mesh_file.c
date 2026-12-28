#include "mesh_file.h"
#include "graphics/graphics.h"
#include "platform/asset.h"

#include <float.h>
#include <stdlib.h>
#include <string.h>

enum { HEADER_BYTES = 20, PBR_HEADER_BYTES = 28, DRAW_BYTES = 40, TEXTURE_BYTES = 20 };

static_assert(sizeof(uint32_t) == 4 && sizeof(float) == 4 && FLT_RADIX == 2 &&
              FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128);
static_assert(sizeof(float) % _Alignof(uint16_t) == 0);
static_assert(sizeof(olivia_texture) % _Alignof(olivia_draw) == 0 &&
              sizeof(olivia_draw) % _Alignof(float) == 0);
static_assert(PBR_HEADER_BYTES + 32ull * UINT16_MAX + 2ull * OLIVIA_MAX_INDICES +
              OLIVIA_MAX_DRAWS * (DRAW_BYTES + sizeof(olivia_draw)) +
              OLIVIA_MAX_TEXTURES * (TEXTURE_BYTES + sizeof(olivia_texture)) +
              OLIVIA_MAX_TEXEL_BYTES <= SIZE_MAX);

static uint32_t read_u32(const unsigned char *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static float read_float(const unsigned char *p) {
    const uint32_t bits = read_u32(p);
    float component;
    memcpy(&component, &bits, sizeof component);
    return component;
}

static const char *decode(olivia_pbr *surface, unsigned char *storage, size_t payload_bytes,
                          size_t pixel_bytes) {
    // Place aligned native descriptors before the payload. Decode the packed
    // vertex and index arrays in place. Their offsets are multiples of four
    // for valid files, but verify the pixel lengths before casting indices.
    olivia_texture *textures = (olivia_texture *)storage;
    olivia_draw *draws = (olivia_draw *)(textures + surface->texture_count);
    unsigned char *bytes = (unsigned char *)(draws + surface->draw_count);
    const uint32_t vertices = surface->mesh.vertex_count;
    const uint32_t count = surface->mesh.index_count;
    const size_t components = vertices * (surface->draw_count ? 8 : 3);
    float *positions = (float *)bytes;
    for (size_t i = 0; i < components; ++i) {
        positions[i] = read_float(bytes + 4 * i);
    }
    surface->mesh.positions = positions;
    if (surface->draw_count) {
        surface->normal_uv = positions + 3 * vertices;
        surface->draws = draws;
        surface->textures = surface->texture_count ? textures : NULL;
        const unsigned char *p = bytes + 4 * components;
        for (size_t i = 0; i < surface->draw_count; ++i, p += DRAW_BYTES) {
            draws[i] = (olivia_draw){
                .first_index = read_u32(p),
                .index_count = read_u32(p + 4),
                .base_texture = read_u32(p + 8),
                .mr_texture = read_u32(p + 12),
                .base_color = {read_float(p + 16), read_float(p + 20),
                               read_float(p + 24), read_float(p + 28)},
                .metallic = read_float(p + 32),
                .roughness = read_float(p + 36),
            };
        }
        const unsigned char *pixels = p + surface->texture_count * TEXTURE_BYTES;
        for (size_t i = 0; i < surface->texture_count; ++i, p += TEXTURE_BYTES) {
            const uint32_t size = read_u32(p + 16);
            if (size % 4 || size > pixel_bytes) {
                return "Invalid texture byte length";
            }
            textures[i] = (olivia_texture){
                .width = read_u32(p),
                .height = read_u32(p + 4),
                .levels = read_u32(p + 8),
                .srgb = read_u32(p + 12),
                .size_bytes = size,
                .pixels = pixels,
            };
            pixels += size;
            pixel_bytes -= size;
        }
        if (pixel_bytes) {
            return "Unexpected texture bytes";
        }
    }
    unsigned char *index_bytes = bytes + payload_bytes - 2 * count;
    uint16_t *indices = (uint16_t *)index_bytes;
    for (size_t i = 0; i < count; ++i) {
        const unsigned char *p = index_bytes + 2 * i;
        indices[i] = (uint16_t)(p[0] | p[1] << 8);
    }
    surface->mesh.indices = indices;
    if (surface->draw_count) {
        return graphics_valid_pbr(surface) ? NULL : "Invalid PBR mesh, material or texture";
    }
    return graphics_valid_mesh(&surface->mesh) ? NULL : "Nonfinite mesh position or out-of-range index";
}

const char *mesh_file_read(FILE *file, mesh_file *out) {
    unsigned char header[PBR_HEADER_BYTES];
    if (fread(header, 1, HEADER_BYTES, file) != HEADER_BYTES) {
        return "Cannot read complete mesh header";
    }
    if (memcmp(header, "OMSH", 4) != 0) {
        return "Invalid mesh magic";
    }
    const uint32_t version = read_u32(header + 4);
    if (version != 1 && version != 2) {
        return "Unsupported mesh version";
    }
    if (read_u32(header + 8) != version) {
        return "Unsupported mesh layout";
    }
    const uint32_t vertices = read_u32(header + 12);
    const uint32_t count = read_u32(header + 16);
    if (!vertices || vertices > UINT16_MAX || !count || count > OLIVIA_MAX_INDICES || count % 3) {
        return "Invalid mesh counts";
    }
    olivia_pbr surface = {.mesh = {.vertex_count = vertices, .index_count = count}};
    const size_t header_bytes = version == 2 ? PBR_HEADER_BYTES : HEADER_BYTES;
    size_t fixed_bytes = 12 * vertices + 2 * count;
    if (version == 2) {
        if (fread(header + HEADER_BYTES, 1, 8, file) != 8) {
            return "Cannot read complete PBR header";
        }
        surface.draw_count = read_u32(header + 20);
        surface.texture_count = read_u32(header + 24);
        if (!surface.draw_count || surface.draw_count > OLIVIA_MAX_DRAWS ||
            surface.texture_count > OLIVIA_MAX_TEXTURES) {
            return "Invalid PBR counts";
        }
        fixed_bytes += 20 * vertices + DRAW_BYTES * surface.draw_count +
                       TEXTURE_BYTES * surface.texture_count;
    }
    const long length = fseek(file, 0, SEEK_END) ? -1 : ftell(file);
    const size_t max_pixels = surface.texture_count ? OLIVIA_MAX_TEXEL_BYTES : 0;
    if (length < (long)(header_bytes + fixed_bytes) ||
        length > (long)(header_bytes + fixed_bytes + max_pixels) ||
        fseek(file, (long)header_bytes, SEEK_SET)) {
        return "Invalid mesh length";
    }
    const size_t payload_bytes = (size_t)length - header_bytes;
    const size_t descriptors = sizeof(olivia_texture) * surface.texture_count +
                               sizeof(olivia_draw) * surface.draw_count;
    unsigned char *storage = malloc(descriptors + payload_bytes);
    if (!storage) {
        return "Cannot allocate mesh";
    }
    if (fread(storage + descriptors, 1, payload_bytes, file) != payload_bytes ||
        fgetc(file) != EOF || ferror(file)) {
        free(storage);
        return "Cannot read exact mesh payload";
    }
    const char *error = decode(&surface, storage, payload_bytes, payload_bytes - fixed_bytes);
    if (error) {
        free(storage);
        return error;
    }
    *out = (mesh_file){surface, storage};
    return NULL;
}

bool mesh_file_load(const char *name, mesh_file *out) {
    char label[ASSET_PATH_BYTES];
    FILE *file = asset_open(name, label);
    if (!file) {
        return false;
    }
    const char *error = mesh_file_read(file, out);
    fclose(file);
    if (error) {
        fprintf(stderr, "%s: %s\n", label, error);
    }
    return !error;
}
