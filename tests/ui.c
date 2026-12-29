#include "../src/ui/core.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ui_context ui, reference;
static int failures;

static void check(bool condition, const char *name) {
    if (!condition) {
        fprintf(stderr, "Failed UI check: %s\n", name);
        ++failures;
    }
}

static void invalid(ui_screen screen, uint32_t id, const char *name) {
    const ui_error error = ui_load(&ui, screen);
    check(error.reason && error.id == id && ui.count == 1 &&
          !strcmp(ui.items[0].text, "Keep"), name);
}

static void validation(void) {
    ui_node nodes[UI_MAX_NODES] = {{.id = 1, .kind = UI_LABEL, .label = "Keep"}};
    check(!ui_load(&ui, (ui_screen){nodes, 1, 0}).reason, "valid");
    const ui_screen screen = {nodes, 2, 0};
    nodes[1] = nodes[0];
    invalid(screen, 1, "duplicate");
    nodes[1].id = 2;
    nodes[1].parent = 1;
    invalid(screen, 2, "leaf parent");
    nodes[0].kind = nodes[1].kind = UI_ROW;
    nodes[0].parent = 2;
    invalid(screen, 1, "cycle");
    nodes[0].parent = 0;
    nodes[1].parent = 17;
    invalid(screen, 2, "missing parent");
    nodes[1] = (ui_node){.id = 2, .kind = UI_NUMBER, .value = 1};
    invalid(screen, 2, "missing slot");
    nodes[1].kind = UI_LABEL;
    invalid((ui_screen){nodes, 2, 1}, 2, "slot on label");
    nodes[1].value = 0;
    nodes[1].width = -1;
    invalid(screen, 2, "negative width");
    nodes[1].width = 0;
    memset(nodes[1].label, 'a', UI_LABEL_BYTES);
    invalid(screen, 2, "long label");
    invalid((ui_screen){nodes, UI_MAX_NODES + 1, 0}, 0, "over capacity");
    for (uint32_t i = 0; i < UI_MAX_NODES; ++i) {
        nodes[i] = (ui_node){.id = i + 1, .kind = UI_NUMBER,
                             .value = UI_MAX_VALUES, .background = 0x80303030};
        memset(nodes[i].label, 'a', UI_LABEL_BYTES - 1);
    }
    check(!ui_load(&ui, (ui_screen){nodes, UI_MAX_NODES, UI_MAX_VALUES}).reason, "capacity");
    ui_layout(&ui, 960, 540, 1);
    int32_t values[UI_MAX_VALUES] = {[UI_MAX_VALUES - 1] = INT32_MIN};
    const ui_output *out = ui_draw(&ui, values);
    check(out && out->count <= UI_MAX_QUADS && out->quads[0].color == 0x80303030 &&
          strstr(ui.items[0].text, "-21474836.48"), "longest number and alpha");
}

static void input(void) {
    ui_node nodes[] = {
        {.id = 1, .kind = UI_LAYER, .x = 10, .y = 10, .width = 60, .height = 40},
        {.id = 2, .parent = 1, .kind = UI_BUTTON, .action = 8, .object = 4},
        {.id = 2, .parent = 1, .kind = UI_BUTTON, .action = 9, .object = 5,
         .x = 40, .width = 60, .label = "Top"},
    };
    check(!ui_load(&ui, (ui_screen){nodes, 3, 0}).reason, "repeated rows");
    ui_layout(&ui, 90, 90, 1);
    check(ui.items[2].clip.width == 20, "nested clipping");
    ui_input press = {.pressed = true, .press_x = 69, .press_y = 10};
    check(ui_route(&ui, press).object == 5 && ui.capture == 2, "topmost");
    check(!ui_route(&ui, (ui_input){.moved = true, .x = 12, .y = 12}).code &&
          ui.hot == 1 && ui.capture == 2, "drag");
    ui_route(&ui, (ui_input){.cancel = true});
    check(ui.capture == -1 && ui.hot == -1 && ui.focus == -1, "cancel");
    press.press_x = 70;
    check(!ui_route(&ui, press).code, "outside clip");
    press.press_x = 51;
    press.released = true;
    check(ui_route(&ui, press).code == 9 && ui.capture == -1, "short tap");
    ui_node reordered[] = {nodes[0], nodes[2], nodes[1]};
    check(!ui_load(&ui, (ui_screen){reordered, 3, 0}).reason, "reorder");
    ui_layout(&ui, 90, 90, 1);
    check(ui_route(&ui, (ui_input){.enter = true}).code == 9, "focus follows key");
    ui_route(&ui, (ui_input){.tab = true});
    check(ui_route(&ui, (ui_input){.enter = true}).code == 8, "tab");
    check(!ui_route(&ui, (ui_input){0}).code, "one action");
    check(ui_draw(&ui, NULL) != NULL, "visible before minimize");
    ui_layout(&ui, 0, 0, 1);
    check(!ui.output.count, "no stale commands");
    check(!ui_route(&ui, press).code && !ui_draw(&ui, NULL), "hidden");
}

static void compare_updates(void) {
    const ui_node nodes[] = {
        {.id = 1, .kind = UI_COLUMN, .padding = 8, .gap = 4},
        {.id = 2, .parent = 1, .kind = UI_NUMBER, .value = 1, .label = "Angle"},
        {.id = 3, .parent = 1, .kind = UI_BUTTON, .action = 3, .label = "Reset"},
    };
    const ui_screen screen = {nodes, 3, 1};
    check(!ui_load(&ui, screen).reason, "load");
    for (int i = 0; i < 300; ++i) {
        const uint32_t w = i < 150 ? 960 : 480;
        const int32_t angle = (i / 3) * 370 - 1000;
        const ui_input event = {.moved = true, .x = 25, .y = i % 2 ? 20 : 130};
        check(!ui_load(&reference, screen).reason, "full load");
        ui_layout(&ui, w, 200, 1);
        ui_layout(&reference, w, 200, 1);
        ui_route(&ui, event);
        ui_route(&reference, event);
        const ui_output *a = ui_draw(&ui, &angle);
        const ui_output *b = ui_draw(&reference, &angle);
        check(a && b && a->count == b->count &&
              !memcmp(a->quads, b->quads, a->count * sizeof(ui_quad)), "draw equality");
        const uint32_t generation = ui.output.generation;
        check(!ui_layout(&ui, w, 200, 1) && ui_draw(&ui, &angle) == a &&
              generation == ui.output.generation, "idle reuse");
    }
    const uint32_t layouts = ui.layouts;
    check(ui_paint_item(&ui, 3, 0, "New", 0, 0xff123456), "appearance");
    ui_draw(&ui, ui.values);
    check(ui.layouts == layouts && !strcmp(ui.items[2].text, "New"), "no relayout");
}

int main(void) {
    validation();
    input();
    compare_updates();
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
