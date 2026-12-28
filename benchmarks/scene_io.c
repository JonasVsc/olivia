#include "scene_file.h"

#include <stdio.h>
#include <string.h>
#include <windows.h>

static bool matches(const scene *a, const scene *b) {
    unsigned char left[SCENE_MAX_BYTES], right[SCENE_MAX_BYTES];
    const size_t size = scene_encode(a, left);
    return size == scene_encode(b, right) && !memcmp(left, right, size);
}

// Windows file timing for scenes.ps1. Work only on its private viewer copy.
int main(int argc, char **argv) {
    scene initial, reopened;
    if (argc != 2 || !scene_file_load(&initial, argv[1], "marker", false)) {
        return 1;
    }
    scene edited = initial;
    if (!scene_edit(&edited, 3, 2, (scene_transform){{0.10f}, 1}) ||
        !scene_edit(&edited, 2, 1, (scene_transform){{0.20f}, 0.5f})) {
        return 1;
    }
    LARGE_INTEGER hz, start, saved, loaded;
    QueryPerformanceFrequency(&hz);
    enum { PAIRS = 100 };
    for (int batch = 0; batch <= 5; ++batch) {
        int retries = 0;
        double write = 0, read = 0;
        for (int i = 0; i < PAIRS; ++i) {
            const scene *next = i % 2 ? &initial : &edited;
            QueryPerformanceCounter(&start);
            if (!scene_file_save(next, argv[1])) {
                // An external file lock can block replacement. Verify rollback
                // and count a single retry, including its cost in the sample.
                ++retries;
                if (!scene_file_load(&reopened, argv[1], "marker", false) ||
                    !matches(&reopened, i % 2 ? &edited : &initial) ||
                    !scene_file_save(next, argv[1])) {
                    return 1;
                }
            }
            QueryPerformanceCounter(&saved);
            if (!scene_file_load(&reopened, argv[1], "marker", false)) {
                return 1;
            }
            QueryPerformanceCounter(&loaded);
            const scene_node *mesh = scene_find(&reopened, 3);
            if (!mesh || mesh->parent != (i % 2 ? 1u : 2u) ||
                mesh->world.position[0] != (i % 2 ? 0 : 0.25f) ||
                mesh->world.scale != (i % 2 ? 1 : 0.5f)) {
                return 1;
            }
            write += (double)(saved.QuadPart - start.QuadPart);
            read += (double)(loaded.QuadPart - saved.QuadPart);
        }
        const double ms = 1000.0 / PAIRS / (double)hz.QuadPart;
        printf("batch=%d save_ms=%.6f reopen_ms=%.6f retries=%d\n", batch, ms * write, ms * read, retries);
    }
    return 0;
}
