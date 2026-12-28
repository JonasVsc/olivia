#ifndef OLIVIA_PLATFORM_H
#define OLIVIA_PLATFORM_H

#include "input.h"
#include <stdbool.h>
#include <stdint.h>

// The caller owns one window from successful init through shutdown.
bool platform_init(void);
void platform_shutdown(void);
// Drain input, waiting while minimized. False requests shutdown.
bool platform_poll(void);
// Consume new presses and report keys still held.
input_sample platform_input(void);

typedef struct viewport_input {
    int x, y, press_x, press_y;
    bool pressed, held, released, toggle, panel;
} viewport_input;

static inline void viewport_motion(viewport_input *pointer, int x, int y) {
    // A later move in the same event batch must preserve the drop position.
    if (pointer->held) {
        pointer->x = x;
        pointer->y = y;
    }
}

viewport_input platform_viewport(void);
void platform_title(const char *title);
uint32_t platform_width(void);
uint32_t platform_height(void);
double platform_time_s(void);

#endif
