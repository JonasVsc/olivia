#ifndef OLIVIA_GRAPHICS_H
#define OLIVIA_GRAPHICS_H

#include "olivia.h"

// Borrow immutable arrays of the declared lengths for validation.
[[nodiscard]] bool graphics_valid_mesh(const olivia_mesh *mesh);
[[nodiscard]] bool graphics_valid_pbr(const olivia_pbr *surface);
// Compare the contents of two validated descriptors, ignoring addresses.
bool graphics_same_mesh(const olivia_mesh *a, const olivia_mesh *b);
bool graphics_same_pbr(const olivia_pbr *a, const olivia_pbr *b);
// Initialize after the window. Borrow a validated mesh only for this call,
// or pass null for the triangle. For PBR pass &surface->mesh and surface.
// Shut down once on success, before the window.
bool graphics_init(const olivia_mesh *mesh, const olivia_pbr *surface);
// Borrow the matching olivia_frame layout for this call.
bool graphics_draw(const float *transform);
void graphics_shutdown(void);

#ifdef OLIVIA_BENCHMARK
extern double graphics_wait_s;
#endif

#endif
