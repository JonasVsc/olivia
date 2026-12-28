#define _CRT_SECURE_NO_WARNINGS
#include "mesh_file.h"

#include <stdlib.h>
#include <string.h>

static int failures;

static void test_prepared(const char *path) {
    mesh_file loaded;
    if (!mesh_file_load(path, &loaded)) {
        ++failures;
        return;
    }
    const olivia_mesh *mesh = &loaded.mesh;
    if (mesh->vertex_count != olivia_geometry.vertex_count ||
        mesh->index_count != olivia_geometry.index_count ||
        memcmp(mesh->positions, olivia_geometry.positions, mesh->vertex_count * 12) ||
        memcmp(mesh->indices, olivia_geometry.indices, mesh->index_count * 2)) {
        fputs("Prepared mesh: expected identical counts and array bytes, got a mismatch\n", stderr);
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
    if (error && (loaded.storage || loaded.mesh.positions || loaded.mesh.indices ||
                  loaded.mesh.vertex_count || loaded.mesh.index_count)) {
        fprintf(stderr, "%s: expected empty output after failure, got partial data\n", name);
        ++failures;
    }
    free(loaded.storage);
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fputs("Expected one prepared mesh path\n", stderr);
        return EXIT_FAILURE;
    }
    test_prepared(argv[1]);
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
