#include "game.h"
#include "engine.h"

#include <stdio.h>
#include <stdlib.h>

static int failures;

static void check(const char *name, double actual, double expected) {
    const double error = actual - expected;
    if (!(error >= -0.000001 && error <= 0.000001)) {
        fprintf(stderr, "%s: expected %.9g, got %.9g\n", name, expected, actual);
        ++failures;
    }
}

int main(void) {
    double fraction = 0;
    check("half tick", engine_steps(&fraction, 1.0 / 240), 0);
    check("negative time", engine_steps(&fraction, -1), 0);
    check("fraction retained", engine_steps(&fraction, 1.0 / 240), 1);
    check("pause limit", engine_steps(&fraction, 5), 8);
    check("pause discarded", engine_steps(&fraction, 0), 0);

    const input_sample none = {0};
    const input_sample right = {.held = INPUT_RIGHT, .pressed = INPUT_RIGHT};
    const input_sample left = {.pressed = INPUT_LEFT};
    game tap = {0};
    game_frame(&tap, 1.0 / 240, right, 960, 540);
    check("no early movement", tap.x, 0);
    game_frame(&tap, 1.0 / 240, none, 960, 540);
    check("tap between ticks", tap.x, 1);
    game_frame(&tap, 1.0 / 120, none, 960, 540);
    check("tap consumed once", tap.x, 1);
    game_frame(&tap, 1.0 / 240, left, 960, 540);
    game_frame(&tap, 1.0 / 15, none, 960, 540);
    check("one tap through eight ticks", tap.x, 0);
    game_frame(&tap, 1.0 / 240, left, 960, 540);
    game_frame(&tap, 1.0 / 15, right, 960, 540);
    check("opposite tap cancels only first tick", tap.x, 7);

    game state = {0};
    const input_sample up_left = {.held = INPUT_LEFT | INPUT_UP};
    const input_sample down_right = {.held = INPUT_RIGHT | INPUT_DOWN};
    const input_sample all = {.held = up_left.held | down_right.held};
    const float *t = game_frame(&state, 0, none, 960, 540);
    check("center x", t[0], 0);
    check("center y", t[1], 0);
    check("landscape x extent", t[2], 0.0675);
    check("landscape y extent", t[3], 0.12);
    game_frame(&state, 1.0 / 60, up_left, 540, 960);
    check("two ticks left", state.x, -2);
    check("two ticks up", state.y, 2);
    check("portrait x extent", state.transform[2], 0.12);
    check("portrait y extent", state.transform[3], 0.0675);
    game_frame(&state, 1, right, 0, 960);
    check("suspended", state.x, -2);
    game_frame(&state, 1, all, 960, 540);
    check("horizontal cancellation", state.x, -2);
    check("vertical cancellation", state.y, 2);

    for (int i = 0; i < 62; ++i) {
        t = game_frame(&state, 1.0 / 60, down_right, 960, 540);
    }
    check("right boundary", t[0] + t[2], 1);
    check("bottom boundary", t[1] - t[3], -1);
    for (int i = 0; i < 122; ++i) {
        t = game_frame(&state, 1.0 / 60, up_left, 540, 960);
    }
    check("left boundary", t[0] - t[2], -1);
    check("top boundary", t[1] + t[3], 1);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
