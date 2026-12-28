#define _CRT_SECURE_NO_WARNINGS
#include "graphics/graphics.h"
#include "mesh_file.h"
#include "scene_file.h"

#include <stdio.h>
#include <stdlib.h>

static bool render(uint8_t *rgba) {
    scene model;
    mesh_file loaded;
    if (!scene_file_load(&model, OLIVIA_SCENE_FILE, OLIVIA_SCENE_ASSET, true) ||
        !mesh_file_load(OLIVIA_MESH_FILE, &loaded)) {
        return false;
    }
#ifdef OLIVIA_PBR
    const olivia_pbr *surface = &loaded.surface;
#else
    const olivia_pbr *surface = NULL;
#endif
    if ((loaded.surface.draw_count != 0) != (surface != NULL)) {
        fprintf(stderr, "%s: Mesh layout does not match the game.\n", OLIVIA_MESH_FILE);
        free(loaded.storage);
        return false;
    }

    const float *camera = olivia_frame(0, (input_sample){0}, GRAPHICS_PREVIEW_WIDTH,
                                       GRAPHICS_PREVIEW_HEIGHT);
    float draw[20];
    scene_draw(&model, camera, surface != NULL, draw);
    double render_s, readback_s;
    const bool ok = graphics_preview(&loaded.surface.mesh, surface, draw, rgba,
                                     &render_s, &readback_s);
    free(loaded.storage);
    if (ok) {
        printf("render_ms=%.3f readback_ms=%.3f\n", render_s * 1000, readback_s * 1000);
    }
    return ok;
}

#ifdef _WIN32
#include <wchar.h>
int wmain(int argc, wchar_t **argv) {
#else
int main(int argc, char **argv) {
#endif
    if (argc != 2) {
        fputs("Usage: olivia_preview <new output.rgba>\n", stderr);
        return EXIT_FAILURE;
    }
    static uint8_t rgba[GRAPHICS_PREVIEW_BYTES];
    if (!render(rgba)) {
        return EXIT_FAILURE;
    }
#ifdef _WIN32
    FILE *file = _wfopen(argv[1], L"wbx");
#else
    FILE *file = fopen(argv[1], "wbx");
#endif
    if (!file) {
#ifdef _WIN32
        _wperror(argv[1]);
#else
        perror(argv[1]);
#endif
        return EXIT_FAILURE;
    }
    const size_t bytes = fwrite(rgba, 1, sizeof rgba, file);
    if (fclose(file) || bytes != sizeof rgba) {
        fputs("Cannot write the complete preview frame.\n", stderr);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
