#ifndef OLIVIA_PLATFORM_H
#define OLIVIA_PLATFORM_H

#include "../input.h"
#include <stdbool.h>
#include <stdint.h>

// The caller owns one window from successful init through shutdown.
bool platform_init(void);
void platform_shutdown(void);
// Drain input, waiting while minimized. False requests shutdown.
bool platform_poll(void);
// Consume new presses and report keys still held.
input_sample platform_input(void);
uint32_t platform_width(void);
uint32_t platform_height(void);
double platform_time_s(void);

#endif
