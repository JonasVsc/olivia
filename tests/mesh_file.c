#define _CRT_SECURE_NO_WARNINGS
#include "mesh_file.h"
#include "graphics/graphics.h"

#include <stdlib.h>
#include <string.h>

static int failures;

static void test_prepared(const char *path) {
    mesh_file loaded;
    if (!mesh_file_load(path, &loaded)) {
        ++failures;
        return;
    }
#ifdef OLIVIA_PBR
    const bool equal = loaded.surface.draw_count && graphics_valid_pbr(&olivia_surface) &&
                       graphics_same_pbr(&loaded.surface, &olivia_surface);
#else
    const bool equal = !loaded.surface.draw_count && graphics_valid_mesh(&olivia_geometry) &&
                       graphics_same_mesh(&loaded.surface.mesh, &olivia_geometry);
#endif
    if (!equal) {
        fputs("Prepared mesh: expected identical counts and array bytes, got a mismatch\n", stderr);
        ++failures;
    }
    free(loaded.storage);
}

static void test_file(const char *name, const unsigned char *bytes, size_t length,
                      const char *expected) {
    FILE *file = tmpfile();
    if (!file || fwrite(bytes, 1, length, file) != length || fseek(file, 0, SEEK_SET)) {
        perror(name);
        if (file) {
            fclose(file);
        }
        ++failures;
        return;
    }
    mesh_file loaded = {0};
    const char *error = mesh_file_read(file, &loaded);
    fclose(file);
    if (expected ? !error || !strstr(error, expected) : error != NULL) {
        fprintf(stderr, "%s: expected %s, got %s\n", name,
                expected ? expected : "success", error ? error : "success");
        ++failures;
    }
    const olivia_pbr *s = &loaded.surface;
    if (error && (loaded.storage || s->mesh.positions || s->mesh.indices || s->mesh.vertex_count ||
                  s->mesh.index_count || s->draw_count || s->texture_count || s->normal_uv ||
                  s->draws || s->textures)) {
        fprintf(stderr, "%s: expected empty output after failure, got partial data\n", name);
        ++failures;
    }
    free(loaded.storage);
}

// Start with one vertex and three zero indices, plus space for a trailing byte.
static void test_bytes(const char *name, size_t length, size_t offset, unsigned char value,
                       const char *expected) {
    unsigned char bytes[39] = {
        'O', 'M', 'S', 'H', 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 3,
    };
    bytes[30] = 0x80; // z = 0x00800000 until its high byte changes.
    bytes[offset] = value;
    test_file(name, bytes, length, expected);
}

static void test_pbr(void) {
    // One vertex with +Z normal, one draw and a 2x1 base texture with both
    // mip levels. Leave three zero indices at 132 and one spare byte.
    unsigned char bytes[139] = {
        'O', 'M', 'S', 'H', 2, 0, 0, 0, 2, 0, 0, 0, 1, 0, 0, 0, 3,
        [20] = 1, [24] = 1, [50] = 0x80, 0x3f,
        [64] = 3, [72] = 255, 255, 255, 255, [90] = 0x80, 0x3f,
        [100] = 2, [104] = 1, [108] = 2, [112] = 1, [116] = 12,
    };
    test_file("textured PBR", bytes, 138, NULL);
    test_file("short PBR header", bytes, 27, "header");
    test_file("truncated last mip", bytes, 134, "texture byte length");
    test_file("trailing PBR byte", bytes, 139, "Unexpected texture bytes");
    const struct {
        const char *name;
        size_t offset;
        unsigned char value;
        const char *error;
    } cases[] = {
        {"wrong PBR layout", 8, 1, "layout"},
        {"missing draw", 20, 0, "counts"},
        {"too many draws", 21, 1, "counts"},
        {"too many textures", 25, 1, "counts"},
        {"zero normal", 51, 0, "PBR mesh"},
        {"uncovered first index", 60, 1, "PBR mesh"},
        {"draw beyond indices", 64, 6, "PBR mesh"},
        {"missing texture", 68, 1, "PBR mesh"},
        {"wrong texture role", 112, 0, "PBR mesh"},
        {"translucent factor", 91, 0, "PBR mesh"},
        {"mip size mismatch", 108, 1, "PBR mesh"},
        {"too many mips", 108, 3, "PBR mesh"},
        {"odd texture length", 116, 11, "texture byte length"},
        {"oversized texture length", 119, 255, "texture byte length"},
        {"last PBR index invalid", 137, 1, "PBR mesh"},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        const size_t offset = cases[i].offset;
        const unsigned char saved = bytes[offset];
        bytes[offset] = cases[i].value;
        test_file(cases[i].name, bytes, 138, cases[i].error);
        bytes[offset] = saved;
    }
    bytes[108] = 1;
    bytes[116] = 8;
    test_file("base level only", bytes, 134, NULL);
    bytes[24] = 0;
    memset(bytes + 68, 255, 4);
    memset(bytes + 100, 0, 6);
    test_file("no texture maps", bytes, 106, NULL);
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fputs("Expected one prepared mesh path\n", stderr);
        return EXIT_FAILURE;
    }
    test_prepared(argv[1]);
    test_pbr();
    test_bytes("smallest mesh", 38, 20, 0, NULL);
    test_bytes("short header", 19, 20, 0, "header");
    test_bytes("wrong magic", 38, 0, 'X', "magic");
    test_bytes("future version", 38, 7, 1, "version");
    test_bytes("unknown layout", 38, 8, 2, "layout");
    test_bytes("zero vertices", 38, 12, 0, "counts");
    test_bytes("oversized vertex count", 38, 14, 1, "counts");
    test_bytes("zero indices", 38, 16, 0, "counts");
    test_bytes("oversized index count", 38, 19, 3, "counts");
    test_bytes("partial triangle", 38, 16, 2, "counts");
    test_bytes("missing byte", 37, 20, 0, "length");
    test_bytes("trailing byte", 39, 20, 0, "length");
    test_bytes("invalid last index", 38, 37, 1, "index");
    test_bytes("infinite position", 38, 31, 0x7f, "position");
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
