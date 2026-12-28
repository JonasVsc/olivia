#ifndef OLIVIA_GRAPHICS_H
#define OLIVIA_GRAPHICS_H

#include <stdbool.h>

// Initialize after the window. Shut down once on success, before the window.
bool graphics_init(void);
// Borrow clip-space center (x, y) and half-extents (x, y) for this call.
bool graphics_draw(const float transform[4]);
void graphics_shutdown(void);

#ifdef OLIVIA_BENCHMARK
extern double graphics_wait_s;
#endif

#endif
