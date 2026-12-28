#include "mesh_file.h"
#include "graphics/graphics.h"
#include "platform/asset.h"

#include <float.h>
#include <stdlib.h>
#include <string.h>

enum { HEADER_BYTES = 20, MAX_INDICES = 1048576 };

static_assert(sizeof(uint32_t) == 4 && sizeof(float) == 4 && FLT_RADIX == 2 &&
              FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128);
static_assert(sizeof(float) % _Alignof(uint16_t) == 0);
static_assert(HEADER_BYTES + 12ull * UINT16_MAX + 2ull * MAX_INDICES <= SIZE_MAX);

static uint32_t read_u32(const unsigned char *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

const char *mesh_file_read(FILE *file, mesh_file *out) {
    unsigned char header[HEADER_BYTES];
    if (fread(header, 1, sizeof header, file) != sizeof header) {
        return "Cannot read complete mesh header";
    }
    if (memcmp(header, "OMSH", 4) != 0) {
        return "Invalid mesh magic";
    }
    if (read_u32(header + 4) != 1) {
        return "Unsupported mesh version";
    }
    if (read_u32(header + 8) != 1) {
        return "Unsupported mesh layout";
    }
    const uint32_t vertices = read_u32(header + 12);
    const uint32_t count = read_u32(header + 16);
    if (!vertices || vertices > UINT16_MAX || !count || count > MAX_INDICES || count % 3) {
        return "Invalid mesh counts";
    }
    const size_t position_bytes = 12 * vertices;
    const size_t payload_bytes = position_bytes + 2 * count;
    if (fseek(file, 0, SEEK_END) || ftell(file) != (long)(HEADER_BYTES + payload_bytes) ||
        fseek(file, HEADER_BYTES, SEEK_SET)) {
        return "Invalid mesh length";
    }

    unsigned char *bytes = malloc(payload_bytes);
    if (!bytes) {
        return "Cannot allocate mesh";
    }
    if (fread(bytes, 1, payload_bytes, file) != payload_bytes || fgetc(file) != EOF || ferror(file)) {
        free(bytes);
        return "Cannot read exact mesh payload";
    }
    // Decode in place. The position block ends on a uint16_t boundary.
    float *positions = (float *)bytes;
    uint16_t *indices = (uint16_t *)(bytes + position_bytes);
    for (size_t i = 0; i < 3 * vertices; ++i) {
        const uint32_t bits = read_u32(bytes + 4 * i);
        float component;
        memcpy(&component, &bits, sizeof component);
        positions[i] = component;
    }
    for (size_t i = 0; i < count; ++i) {
        const unsigned char *p = bytes + position_bytes + 2 * i;
        indices[i] = (uint16_t)(p[0] | p[1] << 8);
    }
    const olivia_mesh mesh = {positions, indices, vertices, count};
    if (!graphics_valid_mesh(&mesh)) {
        free(bytes);
        return "Nonfinite mesh position or out-of-range index";
    }
    *out = (mesh_file){mesh, bytes};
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
