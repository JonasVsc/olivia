#ifndef OLIVIA_PANEL_H
#define OLIVIA_PANEL_H

#include "../graphics/graphics.h"
#include "../platform/platform.h"
#include "../scene.h"

typedef struct panel_button {
    graphics_rect bounds;
    int action;
    uint32_t value;
} panel_button;

typedef struct panel {
    uint32_t selected;
    bool visible, dirty, choosing;
    const char *error;
    unsigned char saved[SCENE_MAX_BYTES];
    int divisor;
    size_t count;
    panel_button buttons[SCENE_MAX_NODES + 10];
    graphics_overlay overlay;
    // At most 320 glyphs with three runs per row, plus controls.
    graphics_rect rects[8192];
} panel;

// Zero-initialize once per project. Call in Edit with a loaded scene and
// its project path. Only this panel edits the scene. Borrow the overlay
// until the next call (null when hidden). Failed saves keep edits pending.
const graphics_overlay *panel_update(panel *p, viewport_input input, uint32_t width,
                                     uint32_t height, scene *model, const char *path);

#endif
