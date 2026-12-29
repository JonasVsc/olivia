#include "panel.h"
#include "../scene_file.h"

#include <stdio.h>
#include <string.h>

enum {
    BACK = 0x131c28, FIELD = 0x1f2c3d, BUTTON = 0x33465e, SELECTED = 0x164049,
    INK = 0xe7eff9, MUTED = 0xa7bada, MINT = 0x69e5cc, GOLD = 0xffc373, RED = 0xff918f,
};

enum { LOCAL = 20, WORLD, STATUS, INDICATOR };
static const uint32_t colors[] = {RED, MINT, 0x92bbff, INK};

typedef struct screen {
    ui_node nodes[UI_MAX_NODES];
    size_t count;
} screen;

// Static decoration never holds focus. Interactive rows use (action, object)
// so selection follows the scene ID across hierarchy edits.
static void add(screen *s, ui_node node, const char *text) {
    if (s->count < UI_MAX_NODES) {
        if (!node.id) {
            node.id = 100 + (uint32_t)s->count;
        }
        if (text) {
            snprintf(node.label, sizeof node.label, "%s", text);
        }
        s->nodes[s->count] = node;
    }
    ++s->count;
}

static void box(screen *s, int x, int y, int w, int h, uint32_t color) {
    add(s, (ui_node){.kind = UI_LABEL, .x = x, .y = y, .width = w, .height = h,
                     .background = 0xff000000 | color}, NULL);
}

static void text(screen *s, int x, int y, const char *label, uint32_t color) {
    add(s, (ui_node){.kind = UI_LABEL, .x = x, .y = y - 7, .height = 16,
                     .foreground = 0xff000000 | color}, label);
}

static void button(screen *s, ui_rect r, uint32_t action, uint32_t object,
                   const char *label, int inset, uint32_t fg, uint32_t bg) {
    add(s, (ui_node){.id = action, .kind = UI_BUTTON, .action = action, .object = object,
                     .x = r.x, .y = r.y, .width = r.width, .height = r.height,
                     .padding = inset, .foreground = 0xff000000 | fg,
                     .background = 0xff000000 | bg}, label);
}

static void hierarchy(screen *p, const scene *s, uint32_t selected, uint32_t parent, int x, int *top, int h) {
    for (size_t i = 0; i < s->count; ++i) {
        const scene_node *node = &s->nodes[i];
        if (node->parent != parent) {
            continue;
        }
        const bool active = node->id == selected;
        const int y = *top + h / 2;
        button(p, (ui_rect){0, *top, 0, h}, PANEL_SELECT, node->id,
               node->name, x + 22, active ? MINT : INK, active ? SELECTED : BACK);
        if (active) {
            box(p, 0, *top, 4, h, MINT);
        }
        if (parent) {
            box(p, x - 8, y - h / 2, 2, h / 2, BUTTON);
            box(p, x - 8, y, 6, 2, BUTTON);
        }
        if (node->id == s->mesh) {
            box(p, x + 2, y - 5, 10, 10, GOLD);
        } else {
            box(p, x, y - 4, 14, 10, MUTED);
            box(p, x, y - 6, 6, 2, MUTED);
        }
        *top += h;
        hierarchy(p, s, selected, node->id, x + 10, top, h);
    }
}

static void prepare_tree(panel *p, const scene *model, bool triangle, int width, int height) {
    screen controls;
    controls.count = 0;
    int d = 1;
    if (model) {
        for (size_t i = 0; i < model->count; ++i) {
            const int needed = 34 + 10 * ((int)model->count - 1) + 12 * (int)strlen(model->nodes[i].name);
            if (needed > width || height < (int)model->count * 24) {
                d = 2;
            }
        }
    }
    box(&controls, 0, 0, 0, 0, BACK);
    if (model) {
        int top = 0;
        const int h = height * d / (int)model->count;
        hierarchy(&controls, model, p->selected, 0, 12, &top, h > 38 ? 38 : h);
    } else {
        box(&controls, 14, 13, 10, 10, GOLD);
        text(&controls, 36, 18, triangle ? "Triangle" : "Mesh", INK);
    }
    const ui_error error = ui_load(&p->tree, (ui_screen){controls.nodes, controls.count, 0});
    if (error.reason) {
        fprintf(stderr, "Outliner %u: %s\n", error.id, error.reason);
        return;
    }
    ui_layout(&p->tree, width, height, d);
}

void outliner_update(panel *p, viewport_input input, uint32_t width,
                     uint32_t height, const scene *model, bool triangle) {
    if (!width || !height) {
        ui_layout(&p->tree, 0, 0, 1);
        return;
    }
    if (model && !p->selected) {
        p->selected = model->mesh;
    }
    if (!p->tree.count || p->tree.width != width || p->tree.height != height) {
        if (input.cancel) {
            (void)ui_route(&p->tree, (ui_input){.cancel = true});
        }
        prepare_tree(p, model, triangle, width, height);
        return;
    }
    const ui_action action = ui_route(&p->tree, viewport_ui(input));
    if (action.code == PANEL_SELECT) {
        p->selected = action.object;
        p->selection_changed = true;
        p->error = NULL;
        prepare_tree(p, model, triangle, width, height);
    }
}

static void number(char label[16], float n) {
    int digits = n > -10 && n < 10 ? 4 : 2;
    int width = snprintf(label, 16, "%.*f", digits, n);
    while (width > 0 && width < 16 && digits > 2 && label[width - 1] == '0') {
        label[--width] = 0;
        --digits;
    }
}

static void refresh(panel *p, const scene *s) {
    const scene_node *node = scene_find(s, p->selected);
    if (!p->choosing) {
        char label[16];
        for (int i = 0; i < 4; ++i) {
            number(label, i < 3 ? node->local.position[i] : node->local.scale);
            ui_paint_item(&p->ui, LOCAL, i, label, 0, 0);
            if (i < 3) {
                number(label, node->world.position[i]);
                ui_paint_item(&p->ui, WORLD, i, label, 0xff000000 | colors[i], 0);
            }
        }
    }
    const uint32_t color = 0xff000000 | (p->error ? RED : p->dirty ? GOLD : MUTED);
    ui_paint_item(&p->ui, INDICATOR, 0, "", 0, color);
    ui_paint_item(&p->ui, STATUS, 0, p->error ? p->error : p->dirty ? "Unsaved" : "Saved", color, 0);
    ui_paint_item(&p->ui, PANEL_SAVE, 0, "Save", 0xff000000 | (p->dirty ? BACK : INK),
                  0xff000000 | (p->dirty ? MINT : BUTTON));
}

static bool prepare(panel *state, const scene *s, int width, int height) {
    screen controls;
    controls.count = 0;
    screen *p = &controls;
    const scene_node *node = scene_find(s, state->selected);
    const scene_node *parent = scene_find(s, node->parent);
    const int d = width >= 308 && height >= 240 ? 1 : 2;
    const int w = width * d, bottom = height * d;
    const int h = bottom / 10 > 40 ? 40 : bottom / 10;
    box(p, 0, 0, 0, 0, BACK);
    box(p, 0, 0, w, h, FIELD);
    text(p, 12, h / 2, node->name, INK);
    const int y = h + h / 2;
    text(p, 12, y, "Parent", MUTED);
    if (parent) {
        button(p, (ui_rect){94, h + 2, w - 106, h - 4}, PANEL_PARENT, 0,
               parent->name, 6, INK, BUTTON);
        for (int i = 0; i < 3; ++i) {
            box(p, w - 26 + i * 2, y - 2 + 2 * i, 10 - 4 * i, 2, MINT);
        }
    } else {
        text(p, 100, y, "None", MUTED);
    }
    if (state->choosing) {
        int row = 2 * h;
        for (size_t i = 0; i < s->count; ++i) {
            const scene_node *group = &s->nodes[i];
            if (scene_can_parent(s, node->id, group->id)) {
                const bool current = node->parent == group->id;
                button(p, (ui_rect){94, row, w - 106, h}, PANEL_ASSIGN, group->id,
                       group->name, 6, current ? MINT : INK, current ? SELECTED : FIELD);
                row += h;
            }
        }
    } else {
        text(p, 12, y + h, "Local (m)", MUTED);
        text(p, w - 120, y + h, "Step 0.05", MUTED);
        static const char *const fields[] = {"X", "Y", "Z", "Scale"};
        for (int i = 0; i < 4; ++i) {
            const int row = y + (i + 2) * h;
            text(p, 12, row, fields[i], colors[i]);
            const uint32_t id = 10 + i;
            add(p, (ui_node){.kind = UI_ROW, .id = id, .x = 82, .y = row - h / 2 + 2,
                             .width = w - 94, .height = h - 4, .gap = 2}, NULL);
            add(p, (ui_node){.kind = UI_BUTTON, .parent = id, .width = 36,
                             .id = PANEL_LESS, .action = PANEL_LESS, .object = i,
                             .align = UI_CENTER}, "-");
            add(p, (ui_node){.kind = UI_LABEL, .parent = id, .style = UI_FIELD,
                             .id = LOCAL, .object = i, .align = UI_CENTER}, NULL);
            add(p, (ui_node){.kind = UI_BUTTON, .parent = id, .width = 36,
                             .id = PANEL_MORE, .action = PANEL_MORE, .object = i,
                             .align = UI_CENTER}, "+");
        }
        text(p, 12, y + 6 * h, "World XYZ (m)", MUTED);
        for (int i = 0; i < 3; ++i) {
            add(p, (ui_node){.kind = UI_LABEL, .id = WORLD, .object = i, .x = w / 3 * i,
                             .y = y + 7 * h - 7, .width = w / 3, .height = 16,
                             .align = UI_CENTER}, NULL);
        }
    }
    const int footer = bottom - h;
    box(p, 0, footer, w, d, BUTTON);
    add(p, (ui_node){.kind = UI_LABEL, .id = INDICATOR, .x = 12, .y = footer + h / 2 - 4,
                     .width = 8, .height = 8}, NULL);
    add(p, (ui_node){.kind = UI_LABEL, .id = STATUS, .x = 30, .y = footer, .height = h}, NULL);
    button(p, (ui_rect){w - 100, footer + 2, 88, h - 4}, PANEL_SAVE, 0, "Save", 20, INK, BUTTON);
    const ui_error error = ui_load(&state->ui, (ui_screen){p->nodes, p->count, 0});
    if (error.reason) {
        fprintf(stderr, "Inspector %u: %s\n", error.id, error.reason);
        return false;
    }
    ui_layout(&state->ui, width, height, d);
    return true;
}

// Keep cent-aligned values reversible across repeated 0.05 steps.
static float step(float value, int direction) {
    const int cents = (int)(value * 100 + (value < 0 ? -0.5f : 0.5f));
    if (value == cents / 100.0f) {
        return (cents + direction * 5) / 100.0f;
    }
    return value + direction * 0.05f;
}

static void press(panel *p, scene *s, const char *path, ui_action action) {
    const bool choosing = p->choosing;
    p->choosing = false;
    if (!action.code) {
        return;
    }
    p->error = NULL;
    if (action.code == PANEL_PARENT) {
        p->choosing = !choosing;
    } else if (action.code == PANEL_SAVE) {
        if (p->dirty) {
            const scene_file_result result = scene_file_save_checked(s, path, p->saved, p->saved_size);
            if (result != SCENE_FILE_OK) {
                p->error = result == SCENE_FILE_CHANGED ? "File changed" : "Save failed";
                return;
            }
            p->saved_size = scene_encode(s, p->saved);
            p->dirty = false;
        }
    } else {
        const scene_node *node = scene_find(s, p->selected);
        uint32_t parent = node->parent;
        scene_transform t = node->local;
        if (action.code == PANEL_ASSIGN) {
            parent = action.object;
        } else {
            float *field = action.object == 3 ? &t.scale : &t.position[action.object];
            *field = step(*field, action.code == PANEL_LESS ? -1 : 1);
        }
        if (!scene_edit(s, p->selected, parent, t)) {
            p->error = "Out of range";
        } else {
            unsigned char bytes[SCENE_MAX_BYTES];
            const size_t size = scene_encode(s, bytes);
            p->dirty = size != p->saved_size || memcmp(bytes, p->saved, size) != 0;
        }
    }
}

const ui_output *panel_update(panel *p, viewport_input input, uint32_t width,
                              uint32_t height, scene *model, const char *path) {
    if (!model || !width || !height) {
        p->choosing = false;
        ui_layout(&p->ui, 0, 0, 1);
        return NULL;
    }
    if (!p->selected) {
        p->selected = model->mesh;
    }
    if (!p->saved_size) {
        p->saved_size = scene_encode(model, p->saved);
    }
    bool rebuild = p->selection_changed || p->ui.width != width || p->ui.height != height;
    p->selection_changed = false;
    if (rebuild || input.cancel) {
        rebuild |= p->choosing;
        p->choosing = false;
        (void)ui_route(&p->ui, (ui_input){.cancel = true});
    } else {
        const ui_action action = ui_route(&p->ui, viewport_ui(input));
        if (action.code || (input.pressed && p->choosing)) {
            const bool choosing = p->choosing;
            press(p, model, path, action);
            rebuild = choosing != p->choosing;
            if (action.code == PANEL_ASSIGN && p->tree.width && p->tree.height) {
                prepare_tree(p, model, false, p->tree.width, p->tree.height);
            }
            if (!rebuild) {
                refresh(p, model);
            }
        }
    }
    if (rebuild) {
        if (!prepare(p, model, width, height)) {
            return NULL;
        }
        refresh(p, model);
    }
    return ui_draw(&p->ui, NULL);
}
