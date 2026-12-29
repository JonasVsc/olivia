#ifndef OLIVIA_EDITOR_DOCK_H
#define OLIVIA_EDITOR_DOCK_H

#include "../platform/platform.h"

typedef enum dock_panel {
    DOCK_NONE, DOCK_VIEWPORT, DOCK_OUTLINER, DOCK_INSPECTOR, DOCK_BROWSER, DOCK_COUNT
} dock_panel;

enum { DOCK_HEADER = 28, DOCK_GAP = 6 };

typedef struct dock_layout {
    ui_rect frame[DOCK_COUNT], divider[DOCK_COUNT];
    bool crowded;
} dock_layout;

typedef struct dock {
    dock_panel left, center, right, bottom;
    bool open[DOCK_COUNT];
    int left_width, right_width, bottom_height;
    ui_rect area;
    dock_layout layout;
    dock_panel moving, resizing;
    bool closing;
    int start_x, start_y, initial, preferred;
    ui_rect preview;
} dock;

// The editor owns one dock per window. Pass panel IDs from VIEWPORT to
// BROWSER to change visibility. Call dock_update after changing the model
// and before drawing or routing input to the resulting panel bodies.
void dock_reset(dock *d, bool scene);
void dock_toggle(dock *d, dock_panel panel);
// Supply a work area inside the 0..65535 window and window-relative input.
// True consumes the sample, including the release ending a drag. Empty
// frames have no controls. A crowded layout retains all open flags.
bool dock_update(dock *d, ui_rect area, viewport_input input);
bool dock_contains(ui_rect rect, int x, int y);
ui_rect dock_body(ui_rect frame);
ui_rect dock_close(ui_rect frame);

#endif
