#ifndef OLIVIA_UI_CONTROLS_H
#define OLIVIA_UI_CONTROLS_H

#include "core.h"
#include "text.h"

// Consume each span synchronously in logical client pixels, using the
// measuring font. Fills are preclipped. Clip text at the supplied rectangle.
// Coordinates describe the top left. Colors are straight 0xAARRGGBB.
typedef struct ui_painter {
    void *context;
    void (*fill)(void *, ui_rect, uint32_t color);
    void (*text)(void *, const char *, size_t, int x, int y, uint32_t color, ui_rect clip);
} ui_painter;

typedef struct ui_scroll {
    size_t first, last, page;
    int x;
} ui_scroll;

// One focus target can expose an arbitrary number of fixed-height rows.
// Use the same clipped area and positive row height for input and drawing.
void ui_scroll_rows(ui_scroll *scroll, ui_rect area, int height, size_t count, bool follow);
void ui_scroll_by(ui_scroll *scroll, int lines);
void ui_reveal_row(ui_scroll *scroll, size_t index);
size_t ui_row_at(ui_scroll scroll, ui_rect area, int height, size_t count, int y);
size_t ui_list_key(ui_scroll scroll, size_t count, size_t selected, ui_key key);

// Borrow valid UTF-8 for the call. Use LF for line breaks in read-only text.
// Wheel deltas are positive toward the right and bottom.
void ui_scroll_text(ui_scroll *scroll, ui_rect area, ui_metrics font, const char *text,
                    bool follow);
void ui_scroll_move(ui_scroll *scroll, ui_key key, bool ctrl, int dx, int dy);
ui_rect ui_inset(ui_rect area);
void ui_draw_line(ui_painter p, ui_metrics font, ui_rect area, const char *text,
                  uint32_t color, bool center, int scroll);
void ui_draw_edit(ui_painter p, ui_metrics font, ui_rect area, const char *text,
                  uint32_t color, ui_edit edit, bool focused);
void ui_draw_lines(ui_painter p, ui_metrics font, ui_rect area, const char *text,
                   uint32_t color, ui_scroll scroll);
typedef const char *(*ui_row_name)(const void *, size_t);
void ui_draw_list(ui_painter p, ui_metrics font, ui_rect area, int height, ui_scroll scroll,
                  size_t count, size_t selected, ui_row_name name, const void *context);

#endif
