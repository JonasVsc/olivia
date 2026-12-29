#ifndef OLIVIA_EDITOR_WORKSPACE_H
#define OLIVIA_EDITOR_WORKSPACE_H

#include "browser.h"
#include "dock.h"
#include "panel.h"

typedef struct workspace {
    dock docks;
    dock_panel focus, capture;
    ui_context chrome;
    panel inspector;
    browser content;
    catalog assets;
    bool loaded;
    ui_rect viewport, preview;
    uint32_t generations[DOCK_COUNT];
    ui_output output;
} workspace;

// Zero once per project. Keep at a stable address and close assets on
// shutdown. Call in Edit, including the first frame back from Play with
// input.toggle set. Borrow the scene and paths only during this call.
// Return input relative to viewport, or a request to toggle Play.
viewport_input workspace_update(workspace *w, viewport_input input, int width, int height,
                                scene *model, const char *path, bool triangle, const char *manifest);
// Compose after handling content.activated and any browser_error. Borrow
// the output until the next update. Null indicates a composition failure.
const ui_output *workspace_draw(workspace *w);

#endif
