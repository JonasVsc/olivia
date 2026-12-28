#include "olivia.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void check(const char *name, double actual, double expected) {
    const double error = actual - expected;
    if (!(error >= -1e-5 && error <= 1e-5)) {
        fprintf(stderr, "%s: expected %.9g, got %.9g\n", name, expected, actual);
        ++failures;
    }
}

static double project(const float *t, int row, double x, double y, double z) {
    const float *r = t + row * 4;
    return (r[0] * x + r[1] * y + r[2] * z + r[3]) /
           (t[12] * x + t[13] * y + t[14] * z + t[15]);
}

static void hold(unsigned mask, int ticks) {
    for (int i = 0; i < ticks; ++i) {
        olivia_frame(1.0 / 120, (input_sample){.held = mask}, 960, 540);
    }
}

int main(void) {
    const input_sample idle = {0};
    const float *t = olivia_frame(0, idle, 960, 540);
#ifdef OLIVIA_PBR
    float initial[20];
    check("initial eye x", t[16], 0);
    check("initial eye y", t[17], 0);
    check("initial eye z", t[18], 1.75);
    check("eye point", t[19], 1);
#else
    float initial[16];
#endif
    memcpy(initial, t, sizeof initial);
    check("center x", project(t, 0, 0, 0, 0), 0);
    check("center y", project(t, 1, 0, 0, 0), 0);
    check("plaque right edge in pixels", 480 * project(t, 0, 0.5, 0, -0.25), 116.91343);
    check("arrow tip above center", project(t, 1, 0, 0.28, 0.25), 0.32331615);
    check("near depth", project(t, 2, 0, 0, 1.65), 0);
    check("far depth", project(t, 2, 0, 0, -8.25), 1);
    check("portrait keeps address", olivia_frame(0, idle, 540, 960) == t, 1);
    check("portrait right edge in pixels", 270 * project(t, 0, 0.5, 0, -0.25), 207.84610);
    hold(INPUT_LEFT | INPUT_RIGHT | INPUT_UP | INPUT_DOWN, 8);
    check("opposing directions", memcmp(t, initial, sizeof initial), 0);

    hold(INPUT_RIGHT, 120);
    check("quarter turn looks toward -X", t[12], -1);
#ifdef OLIVIA_PBR
    check("side eye x", t[16], 1.75);
    check("side eye z", t[18], 0);
#endif
    check("side right points toward -Z", t[2], -0.97427858);
    check("side near depth", project(t, 2, 1.65, 0, 0), 0);
    hold(INPUT_RIGHT, 120);
    check("half turn looks toward +Z", t[14], 1);
    check("back right points toward -X", t[0], -0.97427858);
    check("back near depth", project(t, 2, 0, 0, -1.65), 0);
    hold(INPUT_RIGHT, 240);
    check("full turn", memcmp(t, initial, sizeof initial), 0);
    hold(INPUT_UP, 130);
    check("upper stop", t[13], -0.96592583);
#ifdef OLIVIA_PBR
    check("elevated eye y", t[17], 1.6903702);
#endif
    check("above has positive up", t[5], 0.44828774);
    hold(INPUT_DOWN, 230);
    check("lower stop", t[13], 0.96592583);
    hold(INPUT_UP, 100);
    check("return from elevation", memcmp(t, initial, sizeof initial), 0);

    const input_sample tap = {.pressed = INPUT_LEFT};
    olivia_frame(1.0 / 240, tap, 960, 540);
    const input_sample right = {.held = INPUT_RIGHT, .pressed = INPUT_RIGHT};
    olivia_frame(1.0 / 120, right, 0, 540);
    olivia_frame(1.0 / 120, right, 960, 0);
    check("zero extent leaves pose unchanged", memcmp(t, initial, sizeof initial), 0);
    olivia_frame(1.0 / 240, idle, 960, 540);
    check("suspended tap survives for one tick", t[12], 0.013089596);
    olivia_frame(1.0 / 15, idle, 960, 540);
    check("tap consumed once", t[12], 0.013089596);
    olivia_frame(0, tap, 960, 540);
    olivia_frame(1.0 / 15, right, 960, 540);
    check("opposite tap cancels only the first tick", t[12], -0.078459096);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
