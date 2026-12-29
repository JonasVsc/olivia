#ifndef OLIVIA_PLATFORM_H
#define OLIVIA_PLATFORM_H

#include "input.h"
#include "../ui/core.h"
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
    bool pressed, held, released, toggle, panel, browser;
    int hover_x, hover_y;
    bool moved, tab, enter, cancel;
} viewport_input;

static inline ui_input viewport_ui(viewport_input p) {
    return (ui_input){
        .x = p.hover_x, .y = p.hover_y, .press_x = p.press_x, .press_y = p.press_y,
        .moved = p.moved, .pressed = p.pressed, .released = p.released,
        .tab = p.tab, .enter = p.enter, .cancel = p.cancel,
    };
}

static inline void viewport_motion(viewport_input *pointer, int x, int y) {
    pointer->moved = true;
    pointer->hover_x = x;
    pointer->hover_y = y;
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
