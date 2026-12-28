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

enum {
    GRAPHICS_PREVIEW_WIDTH = 960,
    GRAPHICS_PREVIEW_HEIGHT = 540,
    GRAPHICS_PREVIEW_BYTES = GRAPHICS_PREVIEW_WIDTH * GRAPHICS_PREVIEW_HEIGHT * 4,
};

// With graphics shut down, borrow a validated mesh and its matching frame
// as for graphics_init and graphics_draw. Supply three disjoint outputs.
// On success write GRAPHICS_PREVIEW_BYTES of top-down display RGBA8 and
// elapsed seconds for draw and readback (record through fence, plus the
// CPU copy for readback). On failure leave outputs untouched. This call
// owns and releases the offscreen renderer in either case.
[[nodiscard]] bool graphics_preview(const olivia_mesh *mesh, const olivia_pbr *surface,
                                    const float *transform, uint8_t *rgba,
                                    double *render_s, double *readback_s);

// Between draws, borrow a validated replacement with the same layout as
// the initial mesh. On failure keep the old asset. As for any device loss,
// an unrecoverable synchronization error also fails the next draw.
[[nodiscard]] bool graphics_replace(const olivia_mesh *mesh, const olivia_pbr *surface);

// Opaque 0xRRGGBB in display space, in pixels from the upper left.
typedef struct graphics_rect {
    int x, y, width, height;
    uint32_t rgb;
} graphics_rect;

typedef struct graphics_overlay {
    const graphics_rect *rects;
    size_t count;
} graphics_overlay;

// Borrow the matching olivia_frame layout and optional overlay for this call.
// Draw the count rectangles in array order, clipped to the render area.
bool graphics_draw(const float *transform, const graphics_overlay *overlay);
// False when the last draw was skipped, including during a resize.
bool graphics_presented(void);
void graphics_shutdown(void);

#ifdef OLIVIA_BENCHMARK
extern double graphics_wait_s;
#endif

#endif
