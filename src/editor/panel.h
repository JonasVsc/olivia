#ifndef OLIVIA_PANEL_H
#define OLIVIA_PANEL_H

#include "../ui/core.h"
#include "../platform/platform.h"
#include "../scene.h"

enum { PANEL_SELECT = 1, PANEL_PARENT, PANEL_ASSIGN, PANEL_LESS, PANEL_MORE, PANEL_SAVE };

typedef struct panel {
    uint32_t selected;
    bool dirty, choosing, selection_changed;
    const char *error;
    unsigned char saved[SCENE_MAX_BYTES];
    size_t saved_size;
    ui_context ui, tree;
} panel;

// Zero-initialize once per project. In Edit call outliner_update before
// panel_update. Use local coordinates and zero dimensions for hidden panes.
// Both views borrow the same model. A null model shows only the primitive
// in the Outliner. Failed saves keep edits pending.
void outliner_update(panel *p, viewport_input input, uint32_t width,
                     uint32_t height, const scene *model, bool triangle);
const ui_output *panel_update(panel *p, viewport_input input, uint32_t width,
                              uint32_t height, scene *model, const char *path);

#endif
