#ifndef OLIVIA_UI_H
#define OLIVIA_UI_H

#include <stddef.h>
#include <stdint.h>

// A screen owns its nodes in paint order. Put parents before children.
// IDs are local to the screen. Repeated leaves share an ID and use
// distinct object IDs. Containers have object 0. Parent 0 is the viewport.
enum {
    UI_MAX_NODES = 128, UI_LABEL_BYTES = 48, UI_MAX_VALUES = 32,
    OLIVIA_UI_ABI = 1,
};

typedef enum ui_kind {
    UI_COLUMN, UI_ROW, UI_LAYER, UI_LABEL, UI_NUMBER, UI_BUTTON
} ui_kind;

typedef enum ui_style {
    UI_DEFAULT, UI_PANEL, UI_FIELD, UI_SELECTED, UI_ACCENT, UI_MUTED
} ui_style;

typedef enum ui_align {
    UI_START, UI_CENTER, UI_END
} ui_align;

typedef struct ui_node {
    uint32_t id, parent, object;
    ui_kind kind;
    ui_style style;
    // Size in design pixels. Zero fills remaining space. Use x/y for
    // roots and layer children. Equal shares for flexible siblings.
    // Each design dimension is in [0, 65535]. For text controls,
    // padding insets the starting edge or offsets centered text right.
    int x, y, width, height, padding, gap;
    ui_align align;
    // Optional overrides in 0xAARRGGBB. Zero selects the style default.
    uint32_t background, foreground;
    // Buttons emit nonzero actions. Numbers read a 1-based slot holding
    // signed hundredths. All other action and value fields are zero.
    uint32_t action, value;
    char label[UI_LABEL_BYTES];
} ui_node;

typedef struct ui_screen {
    const ui_node *nodes;
    size_t count;
    uint32_t values;
} ui_screen;

typedef struct ui_action {
    uint32_t code, id, object;
} ui_action;

// The host copies the definition. Callbacks run on the frame thread.
// Borrow the game state and value array only during a call. In a linked
// game state is null and the provider uses olivia_frame's instance.
// Fill screen.values entries, in slot order. Retain no host pointers.
typedef struct ui_provider {
    uint32_t abi;
    ui_screen screen;
    void (*read)(const void *state, int32_t *values);
    void (*act)(void *state, ui_action action);
} ui_provider;

typedef const ui_provider *(*ui_query_fn)(uint32_t abi);

#ifdef OLIVIA_MODULE
#ifdef _WIN32
__declspec(dllexport)
#else
__attribute__((visibility("default")))
#endif
#endif
// Optional. Return immutable storage valid through unload, or null for
// an unsupported version. Like olivia_query, this can run on a worker.
const ui_provider *olivia_ui_query(uint32_t abi);

#endif
