#include "dock.h"

static int clamp(int value, int low, int high) {
    return value < low ? low : value > high ? high : value;
}

bool dock_contains(ui_rect r, int x, int y) {
    return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
}

ui_rect dock_body(ui_rect frame) {
    if (!frame.height) {
        return (ui_rect){0};
    }
    frame.y += DOCK_HEADER;
    frame.height -= DOCK_HEADER;
    return frame;
}

ui_rect dock_close(ui_rect frame) {
    return (ui_rect){frame.x + frame.width - DOCK_HEADER, frame.y, DOCK_HEADER, DOCK_HEADER};
}

void dock_reset(dock *d, bool scene) {
    *d = (dock){
        .left = DOCK_OUTLINER, .center = DOCK_VIEWPORT,
        .right = DOCK_INSPECTOR, .bottom = DOCK_BROWSER,
        .open = {false, true, true, scene, true},
        .left_width = 208, .right_width = 316, .bottom_height = 172,
    };
}

static int *preference(dock *d, dock_panel panel) {
    return panel == d->left ? &d->left_width :
           panel == d->right ? &d->right_width : &d->bottom_height;
}

static void cancel(dock *d) {
    if (d->resizing) {
        *preference(d, d->resizing) = d->preferred;
    }
    d->moving = d->resizing = DOCK_NONE;
    d->closing = false;
    d->preview = (ui_rect){0};
}

void dock_toggle(dock *d, dock_panel panel) {
    cancel(d);
    d->open[panel] = !d->open[panel];
}

static int min_height(dock_panel panel, int width) {
    // Eight assets fit in two columns in a wide panel.
    if (panel == DOCK_BROWSER && width >= 472) {
        return 142;
    }
    static const int heights[] = {0, 124, 156, 186, 232};
    return heights[panel];
}

static dock_layout arrange(const dock *d) {
    int widths[] = {0, 144, 156, 166, 232};
    const dock_panel left = d->open[d->left] ? d->left : DOCK_NONE;
    const dock_panel center = d->open[d->center] ? d->center : DOCK_NONE;
    const dock_panel right = d->open[d->right] ? d->right : DOCK_NONE;
    const dock_panel bottom = d->open[d->bottom] ? d->bottom : DOCK_NONE;
    const int columns = !!left + !!center + !!right;
    const ui_rect a = d->area;
    const dock_layout crowded = {.crowded = true};
    dock_layout layout = {0};
    if (a.width < widths[bottom] || a.height < min_height(bottom, a.width)) {
        return crowded;
    }
    if (!columns) {
        if (bottom) {
            layout.frame[bottom] = a;
        }
        return layout;
    }
    const int available = a.height - (bottom ? DOCK_GAP : 0);
    if (available - min_height(bottom, a.width) < min_height(DOCK_BROWSER, 232)) {
        // The short row requires a two-column browser. Borrow width from
        // neighboring panels before rejecting the layout.
        widths[DOCK_BROWSER] = 472;
    }
    const int space = a.width - (columns - 1) * DOCK_GAP;
    if (space < widths[left] + widths[center] + widths[right]) {
        return crowded;
    }

    // The center absorbs spare space. Without it the rightmost column fills.
    const int l = !left ? 0 : columns == 1 ? space :
                  clamp(d->left_width, widths[left], space - widths[center] - widths[right]);
    const int r = !right ? 0 : !center ? space - l :
                  clamp(d->right_width, widths[right], space - l - widths[center]);
    const int c = space - l - r;
    int h = min_height(left, l);
    if (h < min_height(center, c)) {
        h = min_height(center, c);
    }
    if (h < min_height(right, r)) {
        h = min_height(right, r);
    }
    if (available < h + min_height(bottom, a.width)) {
        return crowded;
    }
    h = bottom ? available - clamp(d->bottom_height, min_height(bottom, a.width), available - h)
               : available;
    if (bottom) {
        layout.divider[bottom] = (ui_rect){a.x, a.y + h, a.width, DOCK_GAP};
        layout.frame[bottom] = (ui_rect){a.x, a.y + h + DOCK_GAP, a.width, available - h};
    }
    if (left) {
        layout.frame[left] = (ui_rect){a.x, a.y, l, h};
        if (columns > 1) {
            layout.divider[left] = (ui_rect){a.x + l, a.y, DOCK_GAP, h};
        }
    }
    if (center) {
        layout.frame[center] = (ui_rect){a.x + (left ? l + DOCK_GAP : 0), a.y, c, h};
    }
    if (right) {
        const int x = a.x + a.width - r;
        layout.frame[right] = (ui_rect){x, a.y, r, h};
        if (center) {
            layout.divider[right] = (ui_rect){x - DOCK_GAP, a.y, DOCK_GAP, h};
        }
    }
    return layout;
}

static dock_panel target(const dock *d, int x, int y) {
    const ui_rect a = d->area;
    if (!dock_contains(a, x, y)) {
        return DOCK_NONE;
    }
    // A closed slot still accepts a drop along its edge.
    if (!d->open[d->bottom] && y >= a.y + a.height - a.height / 6) {
        return d->bottom;
    }
    if (!d->open[d->left] && x < a.x + a.width / 6) {
        return d->left;
    }
    if (!d->open[d->right] && x >= a.x + a.width - a.width / 6) {
        return d->right;
    }
    if (!d->open[d->center] && x >= a.x + a.width / 3 && x < a.x + 2 * a.width / 3 &&
        y >= a.y + a.height / 3 && y < a.y + 2 * a.height / 3) {
        return d->center;
    }
    for (dock_panel i = DOCK_VIEWPORT; i < DOCK_COUNT; ++i) {
        if (dock_contains(d->layout.frame[i], x, y)) {
            return i;
        }
    }
    return DOCK_NONE;
}

static void move(dock *d, viewport_input input) {
    d->preview = (ui_rect){0};
    const dock_panel other = target(d, input.x, input.y);
    if (!other || other == d->moving ||
        (input.x > d->start_x - 4 && input.x < d->start_x + 4 &&
         input.y > d->start_y - 4 && input.y < d->start_y + 4)) {
        return;
    }
    dock next = *d;
    dock_panel *slots[] = {&next.left, &next.center, &next.right, &next.bottom};
    for (size_t i = 0; i < 4; ++i) {
        if (*slots[i] == d->moving) {
            *slots[i] = other;
        } else if (*slots[i] == other) {
            *slots[i] = d->moving;
        }
    }
    next.layout = arrange(&next);
    if (!next.layout.crowded) {
        if (input.released) {
            *d = next;
        } else {
            d->preview = next.layout.frame[d->moving];
        }
    }
}

static void resize(dock *d, viewport_input input) {
    const int x = clamp(input.x, -65535, 65535);
    const int y = clamp(input.y, -65535, 65535);
    const int delta = d->resizing == d->left ? x - d->start_x :
                      d->resizing == d->right ? d->start_x - x : d->start_y - y;
    int *size = preference(d, d->resizing);
    const int before = *size;
    *size = d->initial + delta;
    const dock_layout next = arrange(d);
    if (next.crowded) {
        *size = before;
        return;
    }
    d->layout = next;
    const ui_rect frame = next.frame[d->resizing];
    const int actual = d->resizing == d->bottom ? frame.height : frame.width;
    *size = actual == d->initial ? d->preferred : actual;
}

bool dock_update(dock *d, ui_rect area, viewport_input input) {
    const bool changed = area.x != d->area.x || area.y != d->area.y ||
                         area.width != d->area.width || area.height != d->area.height;
    d->area = area;
    if (changed || input.cancel) {
        cancel(d);
    }
    d->layout = arrange(d);
    if (d->closing) {
        d->closing = input.held && !input.released;
        return true;
    }
    if (changed || input.cancel || d->layout.crowded) {
        return true;
    }
    if (input.pressed && !d->moving && !d->resizing) {
        const int x = input.press_x, y = input.press_y;
        for (dock_panel i = DOCK_VIEWPORT; i < DOCK_COUNT; ++i) {
            const ui_rect frame = d->layout.frame[i];
            if (dock_contains(d->layout.divider[i], x, y)) {
                d->resizing = i;
                d->preferred = *preference(d, i);
                d->initial = i == d->bottom ? frame.height : frame.width;
            } else if (dock_contains(frame, x, y) && y < frame.y + DOCK_HEADER) {
                if (dock_contains(dock_close(frame), x, y)) {
                    dock_toggle(d, i);
                    d->closing = input.held && !input.released;
                    d->layout = arrange(d);
                    return true;
                }
                d->moving = i;
            } else {
                continue;
            }
            d->start_x = x;
            d->start_y = y;
            break;
        }
    }
    if (!d->moving && !d->resizing) {
        return false;
    }
    if (input.held || input.released) {
        if (d->moving) {
            move(d, input);
        } else {
            resize(d, input);
        }
    }
    if (input.released || !input.held) {
        d->moving = d->resizing = DOCK_NONE;
        d->preview = (ui_rect){0};
    }
    return true;
}
