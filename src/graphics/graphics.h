#ifndef OLIVIA_GRAPHICS_H
#define OLIVIA_GRAPHICS_H

#include "olivia.h"

// Borrow immutable arrays of the declared lengths for validation.
[[nodiscard]] bool graphics_valid_mesh(const olivia_mesh *mesh);
// Initialize after the window. Borrow a validated mesh only for this call,
// or pass null for the triangle. Shut down once on success, before the window.
bool graphics_init(const olivia_mesh *mesh);
// Borrow the matching olivia_frame layout for this call.
bool graphics_draw(const float *transform);
void graphics_shutdown(void);

#ifdef OLIVIA_BENCHMARK
extern double graphics_wait_s;
#endif

#endif
