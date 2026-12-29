// CPU-only comparison. Measure updates in batches so that timer overhead
// is small relative to the cost of returning a cached screen.
#define _POSIX_C_SOURCE 200809L
#include "../src/ui/core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static double now(void) {
    LARGE_INTEGER t, frequency;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart / frequency.QuadPart;
}
#else
#include <time.h>
static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}
#endif

enum { IDLE, HOVER, ANGLE, RESIZE, LIST, CASES, BATCH = 1000 };
static const char *names[] = {"idle", "hover", "angle", "resize", "list"};
static ui_context cached, rebuilt;
static volatile uint32_t checksum;

static const ui_output *render(ui_context *ui, int mode, int i, bool full) {
    if (full) {
        // Recompute layout and output with already resolved IDs.
        ui->divisor = 0;
    }
    ui_layout(ui, mode == RESIZE && i % 2 ? 480 : 960, 540, 1);
    if (mode == HOVER) {
        ui_route(ui, (ui_input){.moved = true, .x = 50, .y = i % 2 ? 100 : 20});
    }
    const int32_t values[] = {mode == ANGLE ? i % 480 * 75 : 0, 0};
    return ui_draw(ui, values);
}

static double measure(ui_context *ui, int mode, bool full) {
    uint32_t sum = 0;
    const double start = now();
    for (int i = 0; i < BATCH; ++i) {
        const ui_output *out = render(ui, mode, i, full);
        sum += out->count + out->quads[out->count - 1].glyph;
    }
    const double end = now();
    checksum += sum;
    return (end - start) * 1e9 / BATCH;
}

int main(void) {
    const ui_provider *provider = olivia_ui_query(OLIVIA_UI_ABI);
    if (ui_validate(provider).reason || provider->screen.values != 2) {
        return EXIT_FAILURE;
    }
    // The application supplies a window of 20 rows from 1,000 logical rows.
    ui_node rows[21] = {{.id = 1, .kind = UI_COLUMN}};
    for (uint32_t i = 1; i <= 20; ++i) {
        rows[i] = (ui_node){.id = 2, .object = i + 490, .parent = 1,
                            .kind = UI_BUTTON, .action = 1};
        snprintf(rows[i].label, UI_LABEL_BYTES, "Row %u of 1000", rows[i].object);
    }
    puts("mode,round,cached_ns,rebuild_ns");
    for (int mode = 0; mode < CASES; ++mode) {
        ui_screen screen = mode == LIST ? (ui_screen){rows, 21, 0} : provider->screen;
        if (ui_load(&cached, screen).reason || ui_load(&rebuilt, screen).reason) {
            return EXIT_FAILURE;
        }
        for (int i = 0; i < BATCH; ++i) {
            const ui_output *a = render(&cached, mode, i, false);
            const ui_output *b = render(&rebuilt, mode, i, true);
            if (!a || !b || a->count != b->count ||
                memcmp(a->quads, b->quads, a->count * sizeof(ui_quad))) {
                return EXIT_FAILURE;
            }
        }
        for (int j = 1; j <= 5; ++j) {
            double a, b;
            if (j % 2) {
                a = measure(&cached, mode, false);
                b = measure(&rebuilt, mode, true);
            } else {
                b = measure(&rebuilt, mode, true);
                a = measure(&cached, mode, false);
            }
            printf("%s,%d,%.2f,%.2f\n", names[mode], j, a, b);
        }
    }
    return checksum ? EXIT_SUCCESS : EXIT_FAILURE;
}
