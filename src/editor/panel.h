#ifndef OLIVIA_PANEL_H
#define OLIVIA_PANEL_H

#include "../ui/core.h"
#include "../platform/platform.h"
#include "../scene.h"

enum { PANEL_SELECT = 1, PANEL_PARENT, PANEL_ASSIGN, PANEL_LESS, PANEL_MORE, PANEL_SAVE };

typedef struct panel {
    uint32_t selected;
    bool visible, dirty, choosing;
    const char *error;
    unsigned char saved[SCENE_MAX_BYTES];
    size_t saved_size;
    ui_context ui;
} panel;

// Zero-initialize once per project. Call in Edit with a loaded scene and
// its project path. Only this panel edits the scene. Borrow the overlay
// until the next call (null when hidden). Failed saves keep edits pending.
const ui_output *panel_update(panel *p, viewport_input input, uint32_t width,
                                     uint32_t height, scene *model, const char *path);

#endif
