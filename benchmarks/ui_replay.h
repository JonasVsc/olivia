#ifndef OLIVIA_UI_REPLAY_H
#define OLIVIA_UI_REPLAY_H

#include "../src/platform/platform.h"
#include <stdio.h>
#include <string.h>

// Drive the same editor loop on either side of the panel migration.
enum { UI_FRAMES = 360 };
static double ui_times[UI_FRAMES][4];

static viewport_input replay_input(const char *mode, size_t frame, uint32_t *w, uint32_t *h) {
    *w = 960;
    *h = 540;
    if (!strcmp(mode, "resize") && (frame & 1)) {
        *w = 480;
        *h = 270;
    }
    if (!strcmp(mode, "hud")) {
        return (viewport_input){.toggle = frame == 0};
    }
    if (!strcmp(mode, "steps") && frame) {
        return (viewport_input){.pressed = true, .press_x = frame & 1 ? 299 : 131, .press_y = 281};
    }
    return (viewport_input){.panel = frame == 0 && strcmp(mode, "hidden") != 0};
}

static void replay_report(void) {
    puts("end_s,update_ms,submit_ms,wait_ms");
    for (size_t i = 0; i < UI_FRAMES; ++i) {
        const double *t = ui_times[i];
        printf("%.7f,%.6f,%.6f,%.6f\n", t[0], t[1], t[2], t[3]);
    }
}

#endif
