#include "game.h"

#include "engine.h"

static int move(int position, int delta) {
    position += delta;
    if (position < -ENGINE_TICK_HZ) {
        return -ENGINE_TICK_HZ;
    }
    return position > ENGINE_TICK_HZ ? ENGINE_TICK_HZ : position;
}

static void advance(game *state, unsigned mask, int ticks) {
    const int dx = !!(mask & INPUT_RIGHT) - !!(mask & INPUT_LEFT);
    const int dy = !!(mask & INPUT_UP) - !!(mask & INPUT_DOWN);
    state->x = move(state->x, dx * ticks);
    state->y = move(state->y, dy * ticks);
}

const float *game_frame(game *state, double elapsed_s, input_sample input,
                        uint32_t width, uint32_t height) {
    if (!width || !height) {
        return state->transform;
    }
    int ticks = (int)engine_steps(&state->fraction, elapsed_s);
    state->pending |= input.pressed;
    if (ticks) {
        // Released taps last one tick. Batch the remaining constant-velocity steps.
        if (state->pending & ~input.held) {
            advance(state, input.held | state->pending, 1);
            --ticks;
        }
        state->pending = 0;
        advance(state, input.held, ticks);
    }

    const float size = 0.12f * (float)(width < height ? width : height);
    const float sx = size / (float)width;
    const float sy = size / (float)height;
    state->transform[0] = (float)state->x * (1.0f - sx) / ENGINE_TICK_HZ;
    state->transform[1] = (float)state->y * (1.0f - sy) / ENGINE_TICK_HZ;
    state->transform[2] = sx;
    state->transform[3] = sy;
    return state->transform;
}
