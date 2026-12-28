#ifndef OLIVIA_GAME_H
#define OLIVIA_GAME_H

#include "input.h"
#include <stdint.h>

typedef struct game {
    double fraction;
    unsigned pending;
    int x, y;
    float transform[4];
} game;

// Start with a zeroed game. A zero extent suspends simulation and drawing.
// The returned center and half-extents are valid until the next frame.
const float *game_frame(game *state, double elapsed_s, input_sample input,
                        uint32_t width, uint32_t height);

#endif
