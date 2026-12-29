#ifndef OLIVIA_GRAPHICS_H
#define OLIVIA_GRAPHICS_H

#include "olivia.h"
#include "../ui/core.h"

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

// Call once after graphics_init for hosts that can present UI.
bool graphics_ui_init(void);

// Borrow the frame and optional prepared UI for this call. Preserve
// context addresses and generations until graphics_shutdown. A null game
// rectangle fills the window. An empty rectangle hides the game. The UI
// always uses the entire window. Borrow the rectangle only for this call.
bool graphics_draw(const float *transform, const ui_output *overlay, const ui_rect *game);
// False when the last draw was skipped, including during a resize.
bool graphics_presented(void);
void graphics_shutdown(void);

#ifdef OLIVIA_BENCHMARK
extern double graphics_wait_s;
#endif

#endif
