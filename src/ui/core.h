#ifndef OLIVIA_UI_CORE_H
#define OLIVIA_UI_CORE_H

#include "ui.h"
#include <stdbool.h>

// All storage belongs to the host. Zero once. Keep the context at a
// stable address while the renderer caches its draw generations.
typedef struct ui_rect {
    int x, y, width, height;
} ui_rect;

typedef struct ui_input {
    int x, y, press_x, press_y;
    bool moved, pressed, released, tab, enter, cancel, reverse;
} ui_input;

typedef struct ui_quad {
    ui_rect bounds;
    uint32_t color, glyph;
} ui_quad;

enum { UI_TEXT_BYTES = UI_LABEL_BYTES + 16, UI_MAX_QUADS = UI_MAX_NODES * UI_TEXT_BYTES };
static_assert(sizeof(ui_quad) == 24 && offsetof(ui_quad, color) == 16);

typedef struct ui_output {
    uint32_t generation, count;
    ui_quad quads[UI_MAX_QUADS];
} ui_output;

typedef struct ui_item {
    ui_node node;
    ui_rect bounds, clip;
    int parent;
    int cursor, fixed, flexible, children;
    uint32_t first, length;
    bool dirty;
    char text[UI_TEXT_BYTES];
} ui_item;

typedef struct ui_context {
    ui_item items[UI_MAX_NODES];
    size_t count;
    uint32_t slots, bindings, width, height, divisor, layouts;
    int32_t values[UI_MAX_VALUES];
    int focus, hot, capture;
    bool changed, initial;
    ui_output output;
} ui_context;

typedef struct ui_error {
    uint32_t id;
    const char *reason;
} ui_error;

// Borrow the screen for this call. On failure leave the context intact.
// ui_validate also checks the module interface before session replacement.
ui_error ui_validate(const ui_provider *provider);
ui_error ui_load(ui_context *ui, ui_screen screen);
const ui_item *ui_find(const ui_context *ui, uint32_t id, uint32_t object);
// Lay out before routing input. Divisor 1 gives full size, 2 compact.
// Returns true if the layout changed. Ignore stale clicks on that frame.
bool ui_layout(ui_context *ui, uint32_t width, uint32_t height, uint32_t divisor);
// Focus a visible button after layout. Missing or inert targets leave focus intact.
bool ui_focus(ui_context *ui, uint32_t id, uint32_t object);
ui_action ui_route(ui_context *ui, ui_input input);
// Refresh a fixed-size label or button without invalidating its layout.
// Failure (missing item, wrong type or oversized text) leaves it intact.
bool ui_paint_item(ui_context *ui, uint32_t id, uint32_t object, const char *label,
                   uint32_t foreground, uint32_t background);
// Supply slots signed values. Borrow output until the next update.
// Null output means no visible controls.
const ui_output *ui_draw(ui_context *ui, const int32_t *values);
const ui_output *ui_read(ui_context *ui, const ui_provider *provider, const void *state);

#endif
