#include "browser.h"

#include <stdio.h>
#include <string.h>

enum {
    BACK = 0x131c28, FIELD = 0x1f2c3d, LINE = 0x33465e, SELECTED = 0x164049,
    INK = 0xe7eff9, MUTED = 0xa7bada, MINT = 0x69e5cc, GOLD = 0xffc373, RED = 0xff918f,
};

enum { ROWS = 8, NAME_CHARS = 27, DETAIL_CHARS = 34 };
enum { MARK = BROWSER_NEXT + 1, DETAIL, DECORATION };

static const struct {
    const char *name;
    uint32_t ink, fill;
} types[] = {
    [ASSET_MESH] = {"Mesh", GOLD, 0x41352a},
    [ASSET_SCENE] = {"Scene", 0x92bbff, 0x203958},
    [ASSET_BLEND] = {"Blend", 0xffa393, 0x452f35},
    [ASSET_GLB] = {"GLB", 0xcab2ff, 0x342e50},
};

typedef struct screen {
    ui_node nodes[UI_MAX_NODES];
    size_t count;
} screen;

static void add(screen *s, ui_node n, const char *text) {
    if (s->count < UI_MAX_NODES) {
        if (!n.id) {
            n.id = DECORATION + (uint32_t)s->count;
        }
        if (text) {
            snprintf(n.label, sizeof n.label, "%s", text);
        }
        s->nodes[s->count] = n;
    }
    ++s->count;
}

static void box(screen *s, int x, int y, int w, int h, uint32_t color) {
    add(s, (ui_node){.kind = UI_LABEL, .x = x, .y = y, .width = w, .height = h,
                     .background = 0xff000000 | color}, NULL);
}

static void label(screen *s, int x, int y, int w, int h, ui_align align,
                  const char *text, uint32_t color) {
    add(s, (ui_node){.kind = UI_LABEL, .x = x, .y = y, .width = w, .height = h,
                     .align = align, .foreground = 0xff000000 | color}, text);
}

static void page_button(screen *s, int x, uint32_t id, const char *title, bool enabled) {
    add(s, (ui_node){.id = id, .kind = enabled ? UI_BUTTON : UI_LABEL,
                     .action = enabled ? id : 0, .x = x, .y = 482,
                     .width = 88, .height = 36, .align = UI_CENTER,
                     .foreground = enabled ? 0 : 0xff8195ae,
                     .background = enabled ? 0 : 0xff000000 | FIELD}, title);
}

// One glyph per byte in the editor atlas. Keep both the project folder
// and the filename visible. Never use this abbreviated text as an item key.
static void abbreviate(char *out, size_t width, const char *path) {
    const size_t length = strlen(path);
    if (length > width) {
        const char *first = strchr(path, '/');
        const size_t head = first && (size_t)(first - path) < width / 3 ?
                            (size_t)(first - path) + 1 : width / 4;
        const char *tail = path + length - (width - head - 3);
        const char *next = strchr(tail, '/');
        if (next && (size_t)(next - tail) < width / 4) {
            tail = next;
        }
        memcpy(out, path, head);
        memcpy(out + head, "...", 3);
        memcpy(out + head + 3, tail, strlen(tail) + 1);
    } else {
        memcpy(out, path, length + 1);
    }
    for (; *out; ++out) {
        if (*out == '\\') {
            *out = '/';
        }
    }
}

static size_t visible_rows(const browser *b, const catalog *list) {
    const size_t remaining = list->count - b->first;
    return remaining < ROWS ? remaining : ROWS;
}

static void details(browser *b, const catalog_item *item) {
    char path[2 * DETAIL_CHARS + 1];
    abbreviate(path, b->error ? DETAIL_CHARS : 2 * DETAIL_CHARS,
               b->error ? b->subject : item ? item->label : "");
    const bool split = b->error || strlen(path) > DETAIL_CHARS;
    ui_paint_item(&b->ui, DETAIL, 1, b->error ? b->error : split ? path + DETAIL_CHARS : "",
                  b->error ? 0xff000000 | RED : 0, 0);
    path[DETAIL_CHARS] = 0;
    ui_paint_item(&b->ui, DETAIL, 0, split ? path : "", 0, 0);
    ui_paint_item(&b->ui, DETAIL, 2, split ? "" : item ? path :
                  "Click or Enter to open in Blender", 0xff000000 | (item ? INK : MUTED), 0);
}

const ui_output *browser_error(browser *b, const char *subject, const char *message) {
    b->subject = subject;
    b->error = message;
    details(b, b->selected);
    return ui_draw(&b->ui, NULL);
}

static void paint_selection(browser *b, const catalog *list) {
    const size_t count = visible_rows(b, list);
    for (uint32_t i = 0; i < count; ++i) {
        const catalog_item *item = &list->items[b->first + i];
        const bool selected = item == b->selected;
        char name[NAME_CHARS + 1];
        abbreviate(name, NAME_CHARS, item->label);
        ui_paint_item(&b->ui, BROWSER_SELECT, i, name, selected ? 0xff000000 | MINT : 0,
                      0xff000000 | (selected ? SELECTED : i % 2 ? BACK : 0x192636));
        // Focus and hover override button colors. Keep the selection bar above them.
        ui_paint_item(&b->ui, MARK, i, "", 0, selected ? 0xff000000 | MINT : 0);
    }
    details(b, b->selected);
}

static void assets(screen *s, const browser *b, const catalog *list) {
    char text[UI_LABEL_BYTES];
    snprintf(text, sizeof text, "%zu asset%s", list->count, list->count == 1 ? "" : "s");
    box(s, 12, 62, 448, 34, FIELD);
    label(s, 32, 62, 72, 34, UI_CENTER, "Type", MUTED);
    label(s, 116, 62, 60, 34, UI_START, "Name", MUTED);
    label(s, 176, 62, 268, 34, UI_END, text, MUTED);

    const size_t count = visible_rows(b, list);
    for (uint32_t i = 0; i < count; ++i) {
        const asset_kind kind = list->items[b->first + i].kind;
        const int y = 102 + 38 * (int)i;
        add(s, (ui_node){.kind = UI_BUTTON, .id = BROWSER_SELECT, .object = i,
                         .action = BROWSER_SELECT, .x = 20, .y = y, .width = 432,
                         .height = 36, .padding = 96}, NULL);
        add(s, (ui_node){.kind = UI_LABEL, .id = MARK, .object = i, .x = 20,
                         .y = y, .width = 4, .height = 36}, NULL);
        add(s, (ui_node){.kind = UI_LABEL, .x = 32, .y = y + 6, .width = 72,
                         .height = 24, .align = UI_CENTER,
                         .foreground = 0xff000000 | types[kind].ink,
                         .background = 0xff000000 | types[kind].fill}, types[kind].name);
    }

    box(s, 12, 410, 448, 60, FIELD);
    for (uint32_t i = 0; i < 3; ++i) {
        add(s, (ui_node){.kind = UI_LABEL, .id = DETAIL, .object = i, .x = 28,
                         .y = i == 2 ? 428 : 416 + 24 * (int)i, .width = 416,
                         .height = 24, .align = i == 2 ? UI_CENTER : UI_START}, NULL);
    }
    const size_t page = b->first / ROWS + 1;
    const size_t pages = (list->count - 1) / ROWS + 1;
    snprintf(text, sizeof text, pages < 100000 ? "Page %zu / %zu" : "%zu/%zu", page, pages);
    page_button(s, 28, BROWSER_PREV, "Prev", page > 1);
    label(s, 116, 482, 240, 36, UI_CENTER, text, INK);
    page_button(s, 356, BROWSER_NEXT, "Next", page < pages);
}

static bool prepare(browser *b, const catalog *list, bool small) {
    screen s;
    s.count = 0;
    const bool populated = list && list->count;
    if (small) {
        box(&s, 0, 0, 192, 36, BACK);
        label(&s, 0, 0, 192, 36, UI_CENTER, "Enlarge window", GOLD);
    } else {
        const int height = populated ? 520 : 202;
        box(&s, 10, 10, 452, height, LINE);
        box(&s, 12, 12, 448, height - 4, BACK);
        box(&s, 28, 28, 12, 4, MINT);
        box(&s, 28, 32, 26, 14, MINT);
        label(&s, 66, 12, 224, 50, UI_START, "Content Browser", MINT);
        label(&s, 340, 12, 104, 50, UI_END, "F3 Hide", MUTED);
        if (populated) {
            assets(&s, b, list);
        } else {
            box(&s, 12, 62, 448, 92, FIELD);
            label(&s, 28, 76, 416, 28, UI_CENTER, list ? "No assets found" :
                  "Cannot read project assets", list ? INK : RED);
            label(&s, 28, 112, 416, 28, UI_CENTER, list ? ".omesh  .oscene  .blend  .glb" :
                  "Check the project directory", MUTED);
            label(&s, 28, 154, 416, 56, UI_CENTER, list ? "Reopen with F3 to refresh" :
                  "Reopen with F3 to retry", MUTED);
        }
    }
    const ui_error error = ui_load(&b->ui, (ui_screen){s.nodes, s.count, 0});
    if (error.reason) {
        fprintf(stderr, "Content Browser %u: %s\n", error.id, error.reason);
        return false;
    }
    if (populated && !small) {
        paint_selection(b, list);
    }
    return true;
}

const ui_output *browser_update(browser *b, const catalog *list, viewport_input input,
                                uint32_t width, uint32_t height, bool reset) {
    b->activated = false;
    if (reset) {
        b->error = NULL;
        b->selected = NULL;
        b->first = 0;
        (void)ui_route(&b->ui, (ui_input){.cancel = true});
    }
    bool rebuild = reset || !b->ui.count || b->ui.width != width || b->ui.height != height;
    const bool small = width < 231 || height < 265;
    if (!rebuild && !small && list && list->count) {
        const ui_action action = ui_route(&b->ui, viewport_ui(input));
        if (action.code == BROWSER_SELECT) {
            b->error = NULL;
            b->selected = &list->items[b->first + action.object];
            b->activated = true;
            paint_selection(b, list);
        } else if (action.code == BROWSER_PREV || action.code == BROWSER_NEXT) {
            b->first = action.code == BROWSER_PREV ? b->first - ROWS : b->first + ROWS;
            rebuild = true;
        } else if (input.moved || input.tab || input.cancel) {
            // Show more of an abbreviated path before a single click opens it.
            const int index = input.tab ? b->ui.focus : b->ui.hot;
            const ui_node *row = index >= 0 ? &b->ui.items[index].node : NULL;
            const catalog_item *preview = row && row->action == BROWSER_SELECT ?
                                          &list->items[b->first + row->object] : b->selected;
            if (preview != b->selected || input.tab) {
                b->error = NULL;
            }
            details(b, preview);
        }
    }
    if (rebuild) {
        if (!prepare(b, list, small)) {
            return NULL;
        }
        ui_layout(&b->ui, width, height, width >= 924 && height >= 530 ? 1 : 2);
    }
    return ui_draw(&b->ui, NULL);
}
