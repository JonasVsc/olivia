#include "controls.h"

#include <limits.h>
#include <string.h>

static int clamp(int64_t value, int limit) {
    return value < 0 ? 0 : value > limit ? limit : (int)value;
}

ui_rect ui_inset(ui_rect area) {
    const int padding = area.width > 16 ? 8 : 0;
    area.x += padding;
    area.width -= 2 * padding;
    return area;
}

void ui_scroll_rows(ui_scroll *scroll, ui_rect area, int height, size_t count, bool follow) {
    const bool bottom = scroll->first == scroll->last;
    scroll->page = area.height >= height ? (size_t)(area.height / height) : 1;
    scroll->last = count > scroll->page ? count - scroll->page : 0;
    if ((follow && bottom) || scroll->first > scroll->last) {
        scroll->first = scroll->last;
    }
}

static size_t advance(size_t index, int delta, size_t last) {
    if (delta < 0) {
        const size_t back = (size_t)-(int64_t)delta;
        return back > index ? 0 : index - back;
    }
    return (size_t)delta > last - index ? last : index + (size_t)delta;
}

void ui_scroll_by(ui_scroll *scroll, int lines) {
    scroll->first = advance(scroll->first, lines, scroll->last);
}

void ui_reveal_row(ui_scroll *scroll, size_t index) {
    if (index < scroll->first) {
        scroll->first = index;
    } else if (index - scroll->first >= scroll->page) {
        scroll->first = index - scroll->page + 1;
    }
}

size_t ui_row_at(ui_scroll scroll, ui_rect area, int height, size_t count, int y) {
    if (y < area.y || y >= area.y + area.height || scroll.first >= count) {
        return SIZE_MAX;
    }
    const size_t offset = (size_t)((y - area.y) / height);
    return offset < count - scroll.first ? scroll.first + offset : SIZE_MAX;
}

size_t ui_list_key(ui_scroll scroll, size_t count, size_t selected, ui_key key) {
    if (!count) {
        return SIZE_MAX;
    }
    int delta;
    switch (key) {
    case UI_KEY_HOME: return 0;
    case UI_KEY_END: return count - 1;
    case UI_KEY_UP: delta = -1; break;
    case UI_KEY_DOWN: delta = 1; break;
    case UI_KEY_PAGE_UP: delta = -(int)scroll.page; break;
    case UI_KEY_PAGE_DOWN: delta = (int)scroll.page; break;
    default: return SIZE_MAX;
    }
    if (selected >= count) {
        return key == UI_KEY_UP ? count - 1 : scroll.first;
    }
    return advance(selected, delta, count - 1);
}

// A trailing newline terminates the last row. A partial final line is
// still visible, including while a subprocess is writing it.
static const char *next_line(const char *text, size_t *length) {
    *length = strcspn(text, "\r\n");
    text += *length;
    if (*text == '\r') {
        ++text;
    }
    return *text == '\n' ? text + 1 : text;
}

void ui_scroll_text(ui_scroll *scroll, ui_rect area, ui_metrics font, const char *text,
                    bool follow) {
    int width = 0;
    size_t count = 0;
    while (*text) {
        size_t length;
        const char *next = next_line(text, &length);
        // Stop measuring once the requested horizontal offset fits.
        if (scroll->x && width - area.width < scroll->x) {
            const int pixels = font.width(font.context, text, length);
            if (pixels > width) {
                width = pixels;
            }
        }
        ++count;
        text = next;
    }
    ui_scroll_rows(scroll, area, font.height(font.context), count, follow);
    scroll->x = clamp(scroll->x, width > area.width ? width - area.width : 0);
}

void ui_scroll_move(ui_scroll *scroll, ui_key key, bool ctrl, int dx, int dy) {
    switch (key) {
    case UI_KEY_HOME:
        scroll->x = 0;
        if (ctrl) {
            scroll->first = 0;
        }
        return;
    case UI_KEY_END:
        if (ctrl) {
            scroll->first = scroll->last;
        } else {
            scroll->x = INT_MAX;
        }
        return;
    case UI_KEY_LEFT: dx = -1; break;
    case UI_KEY_RIGHT: dx = 1; break;
    case UI_KEY_UP: dy = -1; break;
    case UI_KEY_DOWN: dy = 1; break;
    case UI_KEY_PAGE_UP: dy = -(int)scroll->page; break;
    case UI_KEY_PAGE_DOWN: dy = (int)scroll->page; break;
    default: break;
    }
    ui_scroll_by(scroll, dy);
    scroll->x = clamp(scroll->x + (int64_t)dx * 32, INT_MAX);
}

void ui_draw_line(ui_painter p, ui_metrics font, ui_rect area, const char *text,
                  uint32_t color, bool center, int scroll) {
    if (!*text || !area.width || !area.height) {
        return;
    }
    const size_t length = strlen(text);
    const int width = center ? font.width(font.context, text, length) : 0;
    const int offset = center && width < area.width ? (area.width - width) / 2 : 0;
    const int y = area.y + (area.height - font.height(font.context)) / 2;
    p.text(p.context, text, length, area.x + offset - scroll, y, color, area);
}

void ui_draw_edit(ui_painter p, ui_metrics font, ui_rect area, const char *text,
                  uint32_t color, ui_edit edit, bool focused) {
    if (!area.width || !area.height) {
        return;
    }
    const int caret = font.width(font.context, text, edit.caret) - edit.scroll;
    if (focused && edit.anchor != edit.caret) {
        const int anchor = font.width(font.context, text, edit.anchor) - edit.scroll;
        const int left = clamp(anchor < caret ? anchor : caret, area.width);
        const int right = clamp(anchor > caret ? anchor : caret, area.width);
        if (left < right) {
            p.fill(p.context, (ui_rect){area.x + left, area.y, right - left, area.height},
                   0xff196db0);
        }
    }
    ui_draw_line(p, font, area, text, color, false, edit.scroll);
    if (focused && caret >= 0 && caret < area.width) {
        const int line = font.height(font.context);
        const int height = line < area.height ? line : area.height;
        const int y = area.y + (area.height - height) / 2;
        p.fill(p.context, (ui_rect){area.x + caret, y, 1, height}, color);
    }
}

void ui_draw_lines(ui_painter p, ui_metrics font, ui_rect area, const char *text,
                   uint32_t color, ui_scroll scroll) {
    const int height = font.height(font.context);
    int y = area.y;
    for (size_t i = 0; *text && y < area.y + area.height; ++i) {
        size_t length;
        const char *next = next_line(text, &length);
        if (i >= scroll.first) {
            if (length) {
                p.text(p.context, text, length, area.x - scroll.x, y, color, area);
            }
            y += height;
        }
        text = next;
    }
}

void ui_draw_list(ui_painter p, ui_metrics font, ui_rect area, int height, ui_scroll scroll,
                  size_t count, size_t selected, ui_row_name name, const void *context) {
    const int bottom = area.y + area.height;
    for (int y = area.y; y < bottom; y += height) {
        const size_t index = ui_row_at(scroll, area, height, count, y);
        if (index == SIZE_MAX) {
            break;
        }
        const ui_rect row = {area.x, y, area.width, y + height > bottom ? bottom - y : height};
        if (selected == index) {
            p.fill(p.context, row, 0xff69e5cc);
        }
        const char *text = name(context, index);
        const int top = y + (height - font.height(font.context)) / 2;
        const ui_rect clip = ui_inset(row);
        p.text(p.context, text, strlen(text), clip.x, top,
               selected == index ? 0xff102634 : 0xffe7eff9, clip);
    }
}
