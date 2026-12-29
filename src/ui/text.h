#ifndef OLIVIA_UI_TEXT_H
#define OLIVIA_UI_TEXT_H

#include <stdbool.h>
#include <stddef.h>

// Measure a borrowed UTF-8 span in logical pixels with the drawing font.
// Width is nonnegative (zero for an empty span). Height is positive.
typedef struct ui_metrics {
    void *context;
    int (*width)(void *, const char *, size_t);
    int (*height)(void *);
} ui_metrics;

typedef enum ui_key {
    UI_KEY_NONE, UI_KEY_TAB, UI_KEY_ENTER, UI_KEY_SPACE,
    UI_KEY_LEFT, UI_KEY_RIGHT, UI_KEY_UP, UI_KEY_DOWN, UI_KEY_HOME, UI_KEY_END,
    UI_KEY_PAGE_UP, UI_KEY_PAGE_DOWN, UI_KEY_BACKSPACE, UI_KEY_DELETE, UI_KEY_A
} ui_key;

// The caller owns a NUL-terminated UTF-8 line and its edit state. Zero
// them together. Caret and anchor are byte offsets at scalar boundaries.
typedef struct ui_edit {
    size_t caret, anchor;
    int scroll;
} ui_edit;

// Insert a nonempty span disjoint from buffer, replacing the selection.
// Capacity includes the terminator. On rejection leave both objects intact.
[[nodiscard]] bool ui_insert(ui_edit *edit, char *buffer, size_t capacity,
                             const char *text, size_t length);
// Return true when the line, caret or selection changes.
bool ui_edit_key(ui_edit *edit, char *buffer, ui_key key, bool shift, bool ctrl);
// Pass x relative to the inner viewport. Reveal after edits and resizes.
void ui_edit_click(ui_edit *edit, const char *buffer, ui_metrics font, int x, bool shift);
void ui_edit_reveal(ui_edit *edit, const char *buffer, ui_metrics font, int width);

// Supply 3 * length + 1 bytes disjoint from input. Replace invalid bytes
// and embedded NULs for display. Return bytes before the final terminator.
size_t ui_sanitize(char *out, const char *input, size_t length);

#endif
