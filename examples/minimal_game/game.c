#include "game.h"

#include "olivia.h"

static int move(int position, int delta) {
    const int speed = 1;
    position += delta * speed;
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

#ifndef OLIVIA_MODULE
const float *olivia_frame(double elapsed_s, input_sample input, uint32_t width, uint32_t height) {
    static game state;
    return game_frame(&state, elapsed_s, input, width, height);
}
#else
static int coordinate(float value) {
    return (int)(value * ENGINE_TICK_HZ + (value < 0 ? -0.5f : 0.5f));
}

static void start(void *storage, float x, float y) {
    game *state = storage;
    *state = (game){.x = coordinate(x), .y = coordinate(y)};
}

static const float *simulate(void *storage, double elapsed_s, input_sample input,
                             uint32_t width, uint32_t height) {
    return game_frame(storage, elapsed_s, input, width, height);
}

const olivia_api *olivia_query(uint32_t abi) {
    static const olivia_api api = {
        .abi = OLIVIA_ABI, .layout = 1, .size = sizeof(game), .alignment = _Alignof(game),
        .start = start, .frame = simulate,
    };
    return abi == OLIVIA_ABI ? &api : NULL;
}
#endif
