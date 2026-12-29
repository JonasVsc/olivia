#include "workspace.h"

#include <stdio.h>
#include <string.h>

enum { BAR = 36, RESET = DOCK_COUNT, PLAY, HANDLE };
static const uint32_t INK = 0xffe7eff9, MUTED = 0xffa7bada, MINT = 0xff69e5cc;
static const uint32_t BACK = 0xff101824, FIELD = 0xff1f2c3d, ACTIVE = 0xff164049;

typedef struct bar {
    ui_node nodes[UI_MAX_NODES];
    size_t count;
    int scale;
} bar;

static void item(bar *b, ui_rect r, const char *label, uint32_t fg, uint32_t bg, uint32_t action) {
    if (b->count >= UI_MAX_NODES) {
        ++b->count;
        return;
    }
    ui_node *n = &b->nodes[b->count++];
    *n = (ui_node){
        .id = (uint32_t)b->count, .kind = action ? UI_BUTTON : UI_LABEL, .action = action,
        .x = r.x * b->scale, .y = r.y * b->scale,
        .width = r.width * b->scale, .height = r.height * b->scale,
        .align = UI_CENTER, .foreground = fg, .background = bg,
    };
    if (label) {
        snprintf(n->label, sizeof n->label, "%s", label);
    }
}

static void strip(bar *b, ui_rect r, uint32_t color) {
    item(b, r, NULL, 0, color, 0);
}

static void title(bar *b, const dock *d, dock_panel id) {
    static const char *const names[] = {NULL, "Viewport", "Outliner", "Inspector", "Content Browser"};
    const ui_rect f = d->layout.frame[id];
    const ui_rect gap = d->layout.divider[id];
    const bool active = d->moving == id;
    const int x = f.x, y = f.y;
    item(b, (ui_rect){x, y, f.width - DOCK_HEADER, DOCK_HEADER},
         names[id], active ? MINT : INK, active ? ACTIVE : FIELD, HANDLE);
    // Keep the title and grip clear of the close button even at minimum width.
    if (b->count <= UI_MAX_NODES) {
        ui_node *n = &b->nodes[b->count - 1];
        n->align = UI_START;
        n->padding = 18 * b->scale;
    }
    for (int i = 0; i < 3; ++i) {
        strip(b, (ui_rect){x + 5, y + 9 + i * 4, 7, 2}, active ? MINT : MUTED);
    }
    item(b, dock_close(f), "x", MUTED, FIELD, HANDLE);
    if (gap.width) {
        item(b, gap, NULL, 0, d->resizing == id ? MINT : BACK, HANDLE);
        const int cx = gap.x + gap.width / 2, cy = gap.y + gap.height / 2;
        strip(b, gap.width == DOCK_GAP ? (ui_rect){cx - 1, cy - 13, 2, 26} :
              (ui_rect){cx - 13, cy - 1, 26, 2}, 0xff50677e);
    }
}

static bool toolbar(workspace *w, int width, int height, bool scene) {
    bar b;
    b.count = 0;
    b.scale = width >= 864 ? 1 : 2;
    const dock *d = &w->docks;
    strip(&b, (ui_rect){0, 0, width, BAR}, BACK);
    static const char *const labels[] = {
        NULL, "Viewport", "Outliner", "Inspector F2", "Content Browser F3", "Reset", "Play F5"
    };
    static const char *const short_labels[] = {NULL, "View", "Tree", "F2", "F3", "Reset", "F5"};
    static const int sizes[] = {0, 116, 116, 162, 234, 84, 104};
    int x = 6;
    for (int i = DOCK_VIEWPORT; i <= PLAY; ++i) {
        if (i == DOCK_INSPECTOR && !scene) {
            continue;
        }
        const bool open = i < DOCK_COUNT && d->open[i];
        const int size = width < 440 ? (width - 12) / 6 - 3 : sizes[i] / b.scale;
        if (size < 1) {
            break;
        }
        if (i == PLAY) {
            x = width - size - 6;
        }
        item(&b, (ui_rect){x, 4, size, BAR - 8}, width < 440 ? short_labels[i] : labels[i],
             i == PLAY ? BACK : open ? MINT : MUTED, i == PLAY ? MINT : open ? ACTIVE : FIELD, i);
        if (open) {
            strip(&b, (ui_rect){x, BAR - 6, size, 2}, MINT);
        }
        x += size + 4;
    }
    bool empty = true;
    for (dock_panel i = DOCK_VIEWPORT; i < DOCK_COUNT; ++i) {
        if (d->layout.frame[i].width) {
            title(&b, d, i);
            empty = false;
        }
    }
    if (empty) {
        item(&b, d->area, d->layout.crowded ? "Enlarge window or close panels" :
             "Choose a panel above", MUTED, BACK, 0);
    }
    const ui_error error = ui_load(&w->chrome, (ui_screen){b.nodes, b.count, 0});
    if (error.reason) {
        fprintf(stderr, "Workspace %u: %s\n", error.id, error.reason);
        return false;
    }
    ui_layout(&w->chrome, width, height, b.scale);
    return true;
}

static viewport_input local(const workspace *w, dock_panel id, viewport_input input) {
    const ui_rect r = dock_body(w->docks.layout.frame[id]);
    if (input.cancel || (input.pressed && w->capture != id)) {
        return (viewport_input){.cancel = true};
    }
    input.tab &= w->focus == id;
    input.enter &= w->focus == id;
    input.held &= w->capture == id;
    input.released &= w->capture == id;
    input.x -= r.x;
    input.y -= r.y;
    input.press_x -= r.x;
    input.press_y -= r.y;
    input.hover_x -= r.x;
    input.hover_y -= r.y;
    return input;
}

static void route(workspace *w, viewport_input input) {
    if (input.cancel || input.pressed) {
        w->capture = DOCK_NONE;
    }
    if (input.pressed) {
        for (dock_panel i = DOCK_VIEWPORT; i < DOCK_COUNT; ++i) {
            if (dock_contains(dock_body(w->docks.layout.frame[i]), input.press_x, input.press_y)) {
                w->capture = w->focus = i;
                break;
            }
        }
    }
    if (!w->focus || !w->docks.open[w->focus]) {
        w->focus = w->docks.open[DOCK_BROWSER] ? DOCK_BROWSER :
                   w->docks.open[DOCK_INSPECTOR] ? DOCK_INSPECTOR :
                   w->docks.open[DOCK_OUTLINER] ? DOCK_OUTLINER :
                   w->docks.open[DOCK_VIEWPORT] ? DOCK_VIEWPORT : DOCK_NONE;
    }
}

viewport_input workspace_update(workspace *w, viewport_input input, int width, int height,
                                scene *model, const char *path, bool triangle, const char *manifest) {
    dock *d = &w->docks;
    const dock previous = *d;
    const bool first = !w->chrome.count;
    const bool resized = first || w->chrome.width != (uint32_t)width ||
                         w->chrome.height != (uint32_t)height;
    const bool returning = input.toggle;
    const bool transition = returning || resized || input.cancel;
    ui_input keys = viewport_ui(input);
    keys.tab = keys.enter = false;
    keys.cancel |= transition || input.panel || input.browser;
    const uint32_t action = ui_route(&w->chrome, keys).code;
    if (action == PLAY) {
        w->content.activated = false;
        return (viewport_input){.toggle = true};
    }
    const bool reset = first || action == RESET;
    if (reset) {
        dock_reset(d, model != NULL);
        w->focus = DOCK_BROWSER;
    }
    const dock_panel toggle = returning ? DOCK_NONE : input.browser ? DOCK_BROWSER :
                              input.panel && model ? DOCK_INSPECTOR :
                              action < DOCK_COUNT ? (dock_panel)action : DOCK_NONE;
    if (toggle) {
        dock_toggle(d, toggle);
        if (d->open[toggle]) {
            w->focus = toggle;
        }
    }
    if (transition || toggle || reset) {
        input = (viewport_input){.cancel = true};
    }
    const ui_rect area = {0, BAR, width, height > BAR ? height - BAR : 0};
    if (dock_update(d, area, input)) {
        // Clicking a title gives its panel keyboard focus without having
        // to activate a control (a browser row launches Blender).
        if (input.pressed && action == HANDLE) {
            for (dock_panel i = DOCK_VIEWPORT; i < DOCK_COUNT; ++i) {
                if (d->open[i] && dock_contains(previous.layout.frame[i], input.press_x, input.press_y)) {
                    w->focus = i;
                    break;
                }
            }
        }
        input = (viewport_input){.cancel = true};
    }
    if (resized || reset || d->moving != previous.moving || d->resizing != previous.resizing ||
        memcmp(d->open, previous.open, sizeof d->open) ||
        d->layout.crowded != previous.layout.crowded ||
        memcmp(d->layout.frame, previous.layout.frame, sizeof d->layout.frame)) {
        if (!toolbar(w, width, height, model != NULL)) {
            w->chrome.count = 0;
            w->content.activated = false;
            return (viewport_input){.cancel = true};
        }
    }

    route(w, input);
    const ui_rect *frame = d->layout.frame;
    const ui_rect tree = dock_body(frame[DOCK_OUTLINER]);
    const ui_rect inspector = dock_body(frame[DOCK_INSPECTOR]);
    const ui_rect browser = dock_body(frame[DOCK_BROWSER]);
    outliner_update(&w->inspector, local(w, DOCK_OUTLINER, input), tree.width, tree.height,
                    model, triangle);
    panel_update(&w->inspector, local(w, DOCK_INSPECTOR, input), inspector.width, inspector.height,
                 model, path);
    const bool opening = d->open[DOCK_BROWSER] && !previous.open[DOCK_BROWSER];
    if (opening) {
        w->loaded = catalog_load(&w->assets, manifest);
    }
    browser_update(&w->content, w->loaded ? &w->assets : NULL, local(w, DOCK_BROWSER, input),
                   browser.width, browser.height, opening || returning);
    w->viewport = dock_body(frame[DOCK_VIEWPORT]);
    const viewport_input view = local(w, DOCK_VIEWPORT, input);
    if (!input.held || input.released) {
        w->capture = DOCK_NONE;
    }
    return returning ? (viewport_input){.toggle = true} : view;
}

static bool append(ui_output *out, const ui_output *part, ui_rect offset) {
    if (part->count > UI_MAX_QUADS - out->count) {
        return false;
    }
    for (uint32_t i = 0; i < part->count; ++i) {
        ui_quad q = part->quads[i];
        q.bounds.x += offset.x;
        q.bounds.y += offset.y;
        out->quads[out->count++] = q;
    }
    return true;
}

const ui_output *workspace_draw(workspace *w) {
    const ui_output *parts[DOCK_COUNT] = {
        [DOCK_NONE] = ui_draw(&w->chrome, NULL),
        [DOCK_OUTLINER] = ui_draw(&w->inspector.tree, NULL),
        [DOCK_INSPECTOR] = ui_draw(&w->inspector.ui, NULL),
        [DOCK_BROWSER] = ui_draw(&w->content.ui, NULL),
    };
    if (!parts[DOCK_NONE]) {
        return NULL;
    }
    const ui_rect r = w->docks.preview;
    bool changed = memcmp(&w->preview, &r, sizeof r) != 0;
    for (size_t i = 0; i < DOCK_COUNT; ++i) {
        const uint32_t generation = parts[i] ? parts[i]->generation : 0;
        changed |= w->generations[i] != generation;
        w->generations[i] = generation;
    }
    ui_output *out = &w->output;
    if (!changed) {
        return out;
    }
    out->count = 0;
    for (size_t i = 0; i < DOCK_COUNT; ++i) {
        const ui_rect offset = dock_body(w->docks.layout.frame[i]);
        if (parts[i] && !append(out, parts[i], offset)) {
            return NULL;
        }
    }
    w->preview = r;
    if (r.width) {
        if (out->count > UI_MAX_QUADS - 5) {
            return NULL;
        }
        out->quads[out->count++] = (ui_quad){r, 0x5269e5cc, 0};
        const ui_rect edges[] = {
            {r.x, r.y, r.width, 3}, {r.x, r.y + r.height - 3, r.width, 3},
            {r.x, r.y, 3, r.height}, {r.x + r.width - 3, r.y, 3, r.height},
        };
        for (int i = 0; i < 4; ++i) {
            out->quads[out->count++] = (ui_quad){edges[i], MINT, 0};
        }
    }
    ++out->generation;
    return out;
}
