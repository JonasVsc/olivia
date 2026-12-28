#include "olivia.h"
#include "graphics/graphics.h"
#include "platform/platform.h"

#include <stdio.h>
#include <stdlib.h>

#ifdef OLIVIA_MESH_FILE
#include "mesh_file.h"
#endif
#ifdef OLIVIA_SCENE_FILE
#include "scene_file.h"
#endif
#ifdef OLIVIA_BENCHMARK
#include "benchmark.h"
#endif

int main(void) {
#ifdef OLIVIA_BENCHMARK
    const double start_s = platform_time_s();
#endif
#ifdef OLIVIA_SCENE_FILE
    scene model;
    float draw[20];
    if (!scene_file_load(&model, OLIVIA_SCENE_FILE, OLIVIA_SCENE_ASSET, true)) {
        return EXIT_FAILURE;
    }
#endif
#ifdef OLIVIA_MESH_FILE
    mesh_file loaded;
    if (!mesh_file_load(OLIVIA_MESH_FILE, &loaded)) {
        return EXIT_FAILURE;
    }
    const olivia_mesh *mesh = &loaded.surface.mesh;
#ifdef OLIVIA_PBR
    const olivia_pbr *surface = &loaded.surface;
#else
    const olivia_pbr *surface = NULL;
#endif
    if ((loaded.surface.draw_count != 0) != (surface != NULL)) {
        fprintf(stderr, "%s: Mesh layout does not match the game.\n", OLIVIA_MESH_FILE);
        free(loaded.storage);
        return EXIT_FAILURE;
    }
#elif defined(OLIVIA_MESH_GAME)
    const olivia_mesh *mesh = &olivia_geometry;
    const olivia_pbr *surface = NULL;
    if (!graphics_valid_mesh(mesh)) {
        fputs("Invalid mesh data.\n", stderr);
        return EXIT_FAILURE;
    }
#else
    const olivia_mesh *mesh = NULL;
    const olivia_pbr *surface = NULL;
#endif
    const bool opened = platform_init();
    const bool ready = opened && graphics_init(mesh, surface);
#ifdef OLIVIA_MESH_FILE
    free(loaded.storage);
#endif
    if (!opened) {
        fputs("Could not open the Olivia window.\n", stderr);
        return EXIT_FAILURE;
    }
    if (!ready) {
        platform_shutdown();
        return EXIT_FAILURE;
    }

#ifdef OLIVIA_BENCHMARK
    int result = EXIT_FAILURE;
#else
    int result = EXIT_SUCCESS;
    double previous_s = platform_time_s();
#endif
    while (platform_poll()) {
#ifdef OLIVIA_BENCHMARK
        const double elapsed_s = 1.0 / 60.0;
        const input_sample input = {.held = benchmark_input()};
#else
        const double now_s = platform_time_s();
        const double elapsed_s = now_s - previous_s;
        const input_sample input = platform_input();
        previous_s = now_s;
#endif
        const float *transform = olivia_frame(elapsed_s, input, platform_width(), platform_height());
#ifdef OLIVIA_SCENE_FILE
        scene_draw(&model, transform, surface != NULL, draw);
        transform = draw;
#endif
        if (!graphics_draw(transform, NULL)) {
            result = EXIT_FAILURE;
            break;
        }
#ifdef OLIVIA_BENCHMARK
        if (graphics_wait_s < 0) {
            fputs("Benchmark aborted: frame skipped before presentation.\n", stderr);
            break;
        }
        if (benchmark_record(start_s, platform_time_s(), graphics_wait_s)) {
            result = EXIT_SUCCESS;
            break;
        }
#endif
    }

    graphics_shutdown();
    platform_shutdown();
    return result;
}
