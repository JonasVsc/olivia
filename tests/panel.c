#include "panel.h"
#include "../src/scene_file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures, saves;
static bool writable;
static scene saved;
static panel ui;

static void check(const char *name, double got, double expected) {
    if (!(got >= expected - 0.00001 && got <= expected + 0.00001)) {
        fprintf(stderr, "%s: expected %g, got %g\n", name, expected, got);
        ++failures;
    }
}

// Exercise the editor's save and retry policy independently of the OS.
scene_file_result scene_file_save_checked(const scene *s, const char *path,
                                          const unsigned char *previous, size_t size) {
    ++saves;
    check("project path", strcmp(path, "my project/marker.oscene"), 0);
    if (!writable) {
        return SCENE_FILE_ERROR;
    }
    unsigned char bytes[SCENE_MAX_BYTES];
    if (scene_encode(&saved, bytes) != size || memcmp(bytes, previous, size)) {
        return SCENE_FILE_CHANGED;
    }
    saved = *s;
    return SCENE_FILE_OK;
}

static const ui_output *update(scene *s, viewport_input input, unsigned w, unsigned h) {
    return panel_update(&ui, input, w, h, s, "my project/marker.oscene");
}

static viewport_input press(int x, int y) {
    return (viewport_input){.pressed = true, .held = true, .press_x = x, .press_y = y};
}

static void click(scene *s, int x, int y) {
    update(s, press(x, y), 960, 540);
}

static void verify_overlay(int width, int height) {
    check("painted", ui.ui.output.count > 0, true);
    check("rectangles fit", ui.ui.output.count < UI_MAX_QUADS, true);
    for (size_t i = 0; i < ui.ui.output.count; ++i) {
        const ui_rect r = ui.ui.output.quads[i].bounds;
        if (r.x < 0 || r.x + r.width > width || r.y < 0 || r.y + r.height > height ||
            r.width <= 0 || r.height <= 0) {
            fprintf(stderr, "rectangle %zu outside %dx%d: %d %d %d %d\n",
                    i, width, height, r.x, r.y, r.width, r.height);
            ++failures;
            return;
        }
    }
}

static void edit_scene(void) {
    scene s = {
        .asset = "marker", .mesh = 25, .count = 3,
        .nodes = {
            {13, 0, "Root", {{0}, 1}, {{0}, 1}},
            {7, 13, "Offset", {{0.2f}, 1}, {{0.2f}, 1}},
            {25, 13, "Marker", {{0}, 1}, {{0}, 1}},
        },
    };
    saved = s;
    const viewport_input toggle = {.panel = true};
    check("initially hidden", update(&s, press(299, 281), 960, 540) == NULL, true);
    check("show", update(&s, toggle, 960, 540) != NULL, true);
    verify_overlay(334, 530);
    check("default mesh", ui.selected, 25);
    click(&s, 190, 213);
    click(&s, 260, 498);
    check("save closes parent list", ui_find(&ui.ui, PANEL_ASSIGN, 7) == NULL, true);
    check("stepper restored", ui_find(&ui.ui, PANEL_MORE, 0) != NULL, true);
    const ui_item *plus = ui_find(&ui.ui, PANEL_MORE, 0);
    check("X step by ID", plus && plus->bounds.x == 280, true);
    click(&s, 299, 281);
    update(&s, (viewport_input){.held = true}, 960, 540);
    update(&s, (viewport_input){0}, 960, 540);
    check("one step per press", s.nodes[2].local.position[0], 0.05);
    click(&s, 131, 281);
    check("undo clears unsaved", ui.dirty, false);
    click(&s, 299, 281);
    click(&s, 299, 281);
    click(&s, 190, 213);
    check("parent menu", ui.choosing, true);
    click(&s, 186, 281);
    check("assigned group", s.nodes[2].parent, 7);
    check("still selected", ui.selected, 25);
    check("same local", s.nodes[2].local.position[0], 0.10);
    check("offset applied", s.nodes[2].world.position[0], 0.30);
    click(&s, 96, 102);
    check("select group", ui.selected, 7);
    for (int i = 0; i < 10; ++i) {
        click(&s, 131, 383);
    }
    check("composed scale", s.nodes[2].world.scale, 0.50);
    check("composed position", s.nodes[2].world.position[0], 0.25);
    click(&s, 260, 498);
    check("failed save", ui.dirty && ui.error, true);
    check("hide", update(&s, toggle, 960, 540) == NULL, true);
    click(&s, 131, 383);
    update(&s, toggle, 960, 540);
    check("kept selection", ui.selected, 7);
    writable = true;
    click(&s, 260, 498);
    check("retry", !ui.dirty && !ui.error, true);
    check("hidden input ignored", saved.nodes[1].local.scale, 0.50);
    click(&s, 260, 498);
    check("skip clean save", saves, 2);
    const scene baseline = saved;
    saved.nodes[1].local.scale = 0.75f;
    click(&s, 299, 281);
    click(&s, 260, 498);
    check("file changed", ui.error && !strcmp(ui.error, "File changed") && ui.dirty, true);
    check("pending edit preserved", s.nodes[1].local.position[0], 0.25);
    check("external edit preserved", saved.nodes[1].local.scale, 0.75);
    click(&s, 260, 498);
    check("retry still blocked", ui.dirty && ui.error, true);
    saved = baseline;
    click(&s, 260, 498);
    check("retry on restored baseline", !ui.dirty && !ui.error, true);
    check("latest save preserved pending edit", saved.nodes[1].local.position[0], 0.25);
    update(&s, press(149, 140), 160, 240);
    check("no partial controls", ui_find(&ui.ui, PANEL_SAVE, 0) == NULL, true);
    update(&s, press(131, 383), 480, 270);
    verify_overlay(167, 265);
    update(&s, press(48, 37), 480, 270);
    check("resized hierarchy", ui.selected, 13);
    update(&s, press(95, 106), 480, 270);
    check("root parent fixed", ui.choosing, false);
    update(&s, press(149, 157), 480, 270);
    check("resized Y step", s.nodes[2].world.position[1], 0.05);
    update(&s, (viewport_input){0}, 960, 540);
    click(&s, 96, 102);
    for (int i = 0; i < 10; ++i) {
        click(&s, 131, 383);
    }
    check("invalid step reported", ui.error && ui.dirty, true);
    check("kept last scale", s.nodes[1].local.scale, 0.05);
}

static void deep_hierarchy(void) {
    scene s = {.mesh = SCENE_MAX_NODES, .count = SCENE_MAX_NODES};
    for (uint32_t i = 0; i < SCENE_MAX_NODES; ++i) {
        // Leaves first in file order. The hierarchy must still start at the root.
        scene_node *node = &s.nodes[SCENE_MAX_NODES - i - 1];
        *node = (scene_node){i + 1, i, "mmmmmmmmmmmmmm0", {{0}, 1}, {{0}, 1}};
        node->name[14] = (char)('0' + i);
    }
    memset(&ui, 0, sizeof ui);
    update(&s, (viewport_input){.panel = true}, 960, 540);
    verify_overlay(334, 530);
    click(&s, 190, 284);
    check("full parent list", ui.choosing, true);
    verify_overlay(334, 530);
    click(&s, 96, 70);
    check("root first", ui.selected, 1);
    click(&s, 96, 210);
    check("leaf last", ui.selected, SCENE_MAX_NODES);
}

int main(void) {
    edit_scene();
    deep_hierarchy();
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
