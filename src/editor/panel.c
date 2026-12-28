#include "panel.h"
#include "../scene_file.h"

#include <stdio.h>
#include <string.h>

enum {
    BACK = 0x131c28, FIELD = 0x1f2c3d, BUTTON = 0x33465e, SELECTED = 0x164049,
    INK = 0xe7eff9, MUTED = 0xa7bada, MINT = 0x69e5cc, GOLD = 0xffc373, RED = 0xff918f,
};
enum { SELECT, PARENT, ASSIGN, LESS, MORE, SAVE };

// Five bits per row, with an eighth row for lowercase descenders.
static const uint8_t glyph[128][8] = {
    ['A'] = {14,17,17,31,17,17,17}, ['a'] = {0,0,14,1,15,17,15},
    ['B'] = {30,17,17,30,17,17,30}, ['b'] = {16,16,30,17,17,17,30},
    ['C'] = {14,17,16,16,16,17,14}, ['c'] = {0,0,15,16,16,16,15},
    ['D'] = {30,17,17,17,17,17,30}, ['d'] = {1,1,15,17,17,17,15},
    ['E'] = {31,16,16,30,16,16,31}, ['e'] = {0,0,14,17,31,16,14},
    ['F'] = {31,16,16,30,16,16,16}, ['f'] = {3,4,4,14,4,4,4},
    ['G'] = {14,17,16,23,17,17,14}, ['g'] = {0,0,15,17,17,15,1,14},
    ['H'] = {17,17,17,31,17,17,17}, ['h'] = {16,16,30,17,17,17,17},
    ['I'] = {14,4,4,4,4,4,14},      ['i'] = {4,0,12,4,4,4,14},
    ['J'] = {7,2,2,2,2,18,12},      ['j'] = {2,0,6,2,2,2,2,12},
    ['K'] = {17,18,20,24,20,18,17}, ['k'] = {16,16,18,20,24,20,18},
    ['L'] = {16,16,16,16,16,16,31}, ['l'] = {12,4,4,4,4,4,14},
    ['M'] = {17,27,21,21,17,17,17}, ['m'] = {0,0,26,21,21,21,21},
    ['N'] = {17,25,21,19,17,17,17}, ['n'] = {0,0,30,17,17,17,17},
    ['O'] = {14,17,17,17,17,17,14}, ['o'] = {0,0,14,17,17,17,14},
    ['P'] = {30,17,17,30,16,16,16}, ['p'] = {0,0,30,17,17,30,16,16},
    ['Q'] = {14,17,17,17,21,18,13}, ['q'] = {0,0,15,17,17,15,1,1},
    ['R'] = {30,17,17,30,20,18,17}, ['r'] = {0,0,22,25,16,16,16},
    ['S'] = {15,16,16,14,1,1,30},   ['s'] = {0,0,15,16,14,1,30},
    ['T'] = {31,4,4,4,4,4,4},       ['t'] = {0,4,14,4,4,4,3},
    ['U'] = {17,17,17,17,17,17,14}, ['u'] = {0,0,17,17,17,17,15},
    ['V'] = {17,17,17,17,17,10,4},  ['v'] = {0,0,17,17,17,10,4},
    ['W'] = {17,17,17,21,21,21,10}, ['w'] = {0,0,17,17,21,21,10},
    ['X'] = {17,17,10,4,10,17,17},  ['x'] = {0,0,17,10,4,10,17},
    ['Y'] = {17,17,10,4,4,4,4},     ['y'] = {0,0,17,17,17,15,1,14},
    ['Z'] = {31,1,2,4,8,16,31},     ['z'] = {0,0,31,2,4,8,31},
    ['0'] = {14,17,19,21,25,17,14}, ['1'] = {4,12,4,4,4,4,14},
    ['2'] = {14,17,1,2,4,8,31},     ['3'] = {30,1,1,14,1,1,30},
    ['4'] = {2,6,10,18,31,2,2},     ['5'] = {31,16,16,30,1,1,30},
    ['6'] = {14,16,16,30,17,17,14}, ['7'] = {31,1,2,4,8,8,8},
    ['8'] = {14,17,17,14,17,17,14}, ['9'] = {14,17,17,15,1,1,14},
    ['+'] = {0,4,4,31,4,4},         ['-'] = {0,0,0,31},
    ['.'] = {0,0,0,0,0,6,6},        ['_'] = {0,0,0,0,0,0,31},
    ['('] = {2,4,8,8,8,4,2},        [')'] = {8,4,2,2,2,4,8},
    ['\''] = {4,4,8},
};

static graphics_rect box(panel *p, int x, int y, int w, int h, uint32_t color) {
    const int d = p->divisor;
    const graphics_rect rect = {x / d, y / d, w / d, h / d, color};
    if (p->overlay.count < sizeof p->rects / sizeof *p->rects) {
        p->rects[p->overlay.count++] = rect;
    }
    return rect;
}

static void text(panel *p, int x, int y, const char *label, uint32_t color) {
    for (; *label; ++label, x += 12) {
        const uint8_t *rows = glyph[(unsigned char)*label];
        for (int i = 0; i < 8; ++i) {
            int start = 0;
            for (int j = 0; j <= 5; ++j) {
                if (!(rows[i] & (16 >> j))) {
                    if (j > start) {
                        box(p, x + 2 * start, y - 7 + 2 * i, 2 * (j - start), 2, color);
                    }
                    start = j + 1;
                }
            }
        }
    }
}

// Keep the hit map and pixels together, including after a resize.
static void button(panel *p, graphics_rect rect, int action, uint32_t value) {
    // One row per node, Parent and Save, and either eight step buttons
    // or a list containing at most every group.
    static_assert(SCENE_MAX_NODES - 1 <= 8);
    p->buttons[p->count++] = (panel_button){rect, action, value};
}

static void hierarchy(panel *p, const scene *s, uint32_t parent, int x, int *top, int h) {
    for (size_t i = 0; i < s->count; ++i) {
        const scene_node *node = &s->nodes[i];
        if (node->parent != parent) {
            continue;
        }
        const bool active = node->id == p->selected;
        const int y = *top + h / 2;
        button(p, box(p, 20, *top, 304, h, active ? SELECTED : BACK), SELECT, node->id);
        if (active) {
            box(p, 20, *top, 4, h, MINT);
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
        text(p, x + 22, y, node->name, active ? MINT : INK);
        *top += h;
        hierarchy(p, s, node->id, x + (x < 66 ? 16 : 10), top, h);
    }
}

static void number(panel *p, int center, int y, float n, uint32_t color) {
    char label[16];
    int digits = n > -10 && n < 10 ? 4 : 2;
    int width = snprintf(label, sizeof label, "%.*f", digits, n);
    while (digits > 2 && label[width - 1] == '0') {
        label[--width] = 0;
        --digits;
    }
    text(p, center - width * 6, y, label, color);
}

static void inspector(panel *p, const scene *s, int top) {
    const scene_node *node = scene_find(s, p->selected);
    const scene_node *parent = scene_find(s, node->parent);
    box(p, 12, top, 320, 44, FIELD);
    text(p, 28, top + 22, "Inspector", MUTED);
    text(p, 318 - (int)strlen(node->name) * 12, top + 22, node->name, INK);
    // Pack up to eight hierarchy rows while keeping Save in the same place.
    const int h = (472 - top - 44) / 8;
    const int y = top + 44 + h / 2;
    text(p, 28, y, "Parent", MUTED);
    if (parent) {
        button(p, box(p, 108, y - h / 2 + 2, 210, h - 4, BUTTON), PARENT, 0);
        text(p, 116, y, parent->name, INK);
        for (int i = 0; i < 3; ++i) {
            box(p, 300 + i * 2, y - 2 + 2 * i, 10 - 4 * i, 2, MINT);
        }
    } else {
        text(p, 116, y, "None", MUTED);
    }
    if (p->choosing) {
        int row = y;
        for (size_t i = 0; i < s->count; ++i) {
            const scene_node *group = &s->nodes[i];
            if (scene_can_parent(s, node->id, group->id)) {
                row += h;
                const bool current = node->parent == group->id;
                button(p, box(p, 108, row - h / 2, 210, h, current ? SELECTED : FIELD),
                       ASSIGN, group->id);
                text(p, 116, row, group->name, current ? MINT : INK);
            }
        }
        return;
    }
    text(p, 28, y + h, "Local (m)", MUTED);
    text(p, 210, y + h, "Step 0.05", MUTED);
    static const char *const fields[] = {"X", "Y", "Z", "Scale"};
    static const uint32_t colors[] = {RED, MINT, 0x92bbff, INK};
    for (int i = 0; i < 4; ++i) {
        const int row = y + (i + 2) * h;
        const int edge = row - h / 2 + 2;
        text(p, 28, row, fields[i], colors[i]);
        button(p, box(p, 112, edge, 38, h - 4, BUTTON), LESS, i);
        button(p, box(p, 280, edge, 38, h - 4, BUTTON), MORE, i);
        box(p, 152, edge, 126, h - 4, FIELD);
        text(p, 126, row, "-", INK);
        text(p, 294, row, "+", INK);
        number(p, 216, row, i < 3 ? node->local.position[i] : node->local.scale, INK);
    }
    text(p, 28, y + 6 * h, "World XYZ (m)", MUTED);
    for (int i = 0; i < 3; ++i) {
        number(p, 74 + 98 * i, y + 7 * h, node->world.position[i], colors[i]);
    }
}

static void paint(panel *p, const scene *s) {
    p->count = 0;
    p->overlay = (graphics_overlay){p->rects, 0};
    box(p, 10, 10, 324, 520, BUTTON);
    box(p, 12, 12, 320, 516, BACK);
    text(p, 28, 36, "Hierarchy", MINT);
    text(p, 234, 36, "F2 Hide", MUTED);
    int top = 60;
    hierarchy(p, s, 0, 34, &top, s->count <= 4 ? 28 : 20);
    inspector(p, s, top + 8);
    box(p, 12, 472, 320, 2, BUTTON);
    const uint32_t color = p->error ? RED : p->dirty ? GOLD : MUTED;
    box(p, 28, 496, 8, 8, color);
    text(p, 46, 500, p->error ? p->error : p->dirty ? "Unsaved" : "Saved", color);
    button(p, box(p, 216, 482, 102, 36, p->dirty ? MINT : BUTTON), SAVE, 0);
    text(p, 244, 500, "Save", p->dirty ? BACK : INK);
}

// Keep cent-aligned values reversible across repeated 0.05 steps.
static float step(float value, int direction) {
    const int cents = (int)(value * 100 + (value < 0 ? -0.5f : 0.5f));
    if (value == cents / 100.0f) {
        return (cents + direction * 5) / 100.0f;
    }
    return value + direction * 0.05f;
}

static void press(panel *p, scene *s, const char *path, int x, int y) {
    const bool choosing = p->choosing;
    p->choosing = false;
    for (size_t i = 0; i < p->count; ++i) {
        const panel_button b = p->buttons[i];
        const graphics_rect r = b.bounds;
        if (x < r.x || x >= r.x + r.width || y < r.y || y >= r.y + r.height) {
            continue;
        }
        p->error = NULL;
        if (b.action == SELECT) {
            p->selected = b.value;
        } else if (b.action == PARENT) {
            p->choosing = !choosing;
        } else if (b.action == SAVE) {
            if (p->dirty && !scene_file_save(s, path)) {
                p->error = "Save failed";
            } else {
                (void)scene_encode(s, p->saved);
                p->dirty = false;
            }
        } else {
            const scene_node *node = scene_find(s, p->selected);
            uint32_t parent = node->parent;
            scene_transform t = node->local;
            if (b.action == ASSIGN) {
                parent = b.value;
            } else {
                float *field = b.value == 3 ? &t.scale : &t.position[b.value];
                *field = step(*field, b.action == LESS ? -1 : 1);
            }
            if (!scene_edit(s, p->selected, parent, t)) {
                p->error = "Out of range";
            } else {
                unsigned char bytes[SCENE_MAX_BYTES];
                const size_t size = scene_encode(s, bytes);
                p->dirty = memcmp(bytes, p->saved, size) != 0;
            }
        }
        return;
    }
}

const graphics_overlay *panel_update(panel *p, viewport_input input, uint32_t width,
                                     uint32_t height, scene *model, const char *path) {
    if (input.panel) {
        p->visible = !p->visible;
    }
    if (!p->visible) {
        return NULL;
    }
    if (!p->selected) {
        p->selected = model->mesh;
        (void)scene_encode(model, p->saved);
    }
    const int divisor = width >= 664 && height >= 530 ? 1 : 2;
    if (width < 167 || height < 265) {
        // Leave no live controls when even the compact panel won't fit.
        p->divisor = 2;
        p->count = 0;
        p->overlay = (graphics_overlay){p->rects, 0};
        box(p, 0, 0, 192, 36, BACK);
        text(p, 12, 18, "Enlarge window", GOLD);
        return &p->overlay;
    }
    if (input.panel || input.toggle || p->divisor != divisor || !p->count) {
        p->choosing = false;
        p->divisor = divisor;
    } else if (input.pressed) {
        press(p, model, path, input.press_x, input.press_y);
    } else {
        return &p->overlay;
    }
    paint(p, model);
    return &p->overlay;
}
