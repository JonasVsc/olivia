#include "browser.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static browser b;
static int failures;

static void check(const char *name, bool result) {
    if (!result) {
        fprintf(stderr, "%s: expected true, got false\n", name);
        ++failures;
    }
}

static bool has_text(const char *text) {
    for (size_t i = 0; i < b.ui.count; ++i) {
        if (!strcmp(b.ui.items[i].text, text)) {
            return true;
        }
    }
    return false;
}

static bool focused(uint32_t code, uint32_t object) {
    return b.ui.focus >= 0 && b.ui.items[b.ui.focus].node.action == code &&
           b.ui.items[b.ui.focus].node.object == object;
}

static uint32_t fill(uint32_t id, uint32_t object) {
    const ui_item *item = ui_find(&b.ui, id, object);
    return item && item->length ? b.ui.output.quads[item->first].color : 0;
}

static viewport_input press(int x, int y) {
    return (viewport_input){.press_x = x, .press_y = y, .pressed = true};
}

static void frame(const catalog *list, viewport_input input) {
    browser_update(&b, list, input, 960, 540, false);
}

static void verify_output(int width, int height, int scale) {
    const ui_output *out = &b.ui.output;
    check("overlay within capacity", out->count && out->count < UI_MAX_QUADS);
    for (uint32_t i = 0; i < out->count; ++i) {
        const ui_quad q = out->quads[i];
        const ui_rect r = q.bounds;
        if (r.x < 0 || r.y < 0 || r.x + r.width > width || r.y + r.height > height ||
            ((q.glyph & 255) && (r.width != 5 * scale || r.height != 8 * scale))) {
            fprintf(stderr, "expected unclipped quad %u within %d x %d, got %d %d %d %d\n",
                    i, width, height, r.x, r.y, r.width, r.height);
            ++failures;
            break;
        }
    }
}

static void open_and_resize(void) {
    catalog_item items[] = {
        {.kind = ASSET_MESH, .path = "/out/box.omesh", .label = "box.omesh",
         .name = "box", .source = "/game/art/cube.glb"},
        {.kind = ASSET_SCENE, .path = "/game/box.oscene", .label = "box.oscene"},
        {.kind = ASSET_BLEND, .path = "/game/art/cube.blend", .label = "art/cube.blend"},
        {.kind = ASSET_GLB, .path = "/game/art/cube.glb", .label = "art/cube.glb"},
    };
    catalog list = {.items = items, .count = 4};
    const viewport_input tab = {.tab = true};
    const viewport_input enter = {.enter = true};
    browser_update(&b, &list, press(60, 120), 960, 540, true);
    check("ignore opening click", !b.selected && !b.activated && b.ui.capture == -1);
    check("type and count", has_text("Mesh") && has_text("Scene") && has_text("Blend") &&
          has_text("GLB") && has_text("4 assets") && has_text("Page 1 / 1"));
    verify_output(462, 530, 2);
    const uint32_t layouts = b.ui.layouts;
    const uint32_t generation = b.ui.output.generation;
    frame(&list, (viewport_input){0});
    check("reuse frame", b.ui.output.generation == generation);
    const uint32_t background = fill(BROWSER_SELECT, 0);
    frame(&list, tab);
    check("Tab paints focus", focused(BROWSER_SELECT, 0) && fill(BROWSER_SELECT, 0) != background);
    frame(&list, enter);
    check("Enter selects registration", b.activated && b.selected == items &&
          !strcmp(b.selected->source, "/game/art/cube.glb"));
    browser_error(&b, b.selected->label, "Cannot start Blender");
    check("report launch error", has_text("Cannot start Blender") && has_text("box.omesh"));
    frame(&list, (viewport_input){.held = true});
    check("activation ends next frame", !b.activated && b.selected == items);
    frame(&list, press(40, 158));
    check("new activation clears error", !has_text("Cannot start Blender"));
    check("press on type selects scene", b.selected == items + 1 && b.activated && b.ui.capture >= 0);
    browser_error(&b, "See terminal for asset path", "Blender exited with an error");
    check("delayed error has no current row label", has_text("See terminal for asset path") &&
          has_text("Blender exited with an error"));
    frame(&list, tab);
    check("Tab previews after an error", !b.error && !b.activated && b.selected == items + 1 &&
          focused(BROWSER_SELECT, 2));
    frame(&list, (viewport_input){.cancel = true, .enter = true});
    check("cancel clears capture and focus", !b.activated && b.ui.capture < 0 && b.ui.focus < 0);
    check("selection needs no layout", b.ui.layouts == layouts);

    browser_update(&b, &list, press(80, 98), 231, 265, false);
    check("ignore resize click", !b.activated && b.selected == items + 1);
    verify_output(231, 265, 1);
    browser_update(&b, &list, press(80, 98), 231, 265, false);
    check("compact row", b.activated && b.selected == items + 2);
    browser_update(&b, &list, enter, 230, 265, false);
    check("too narrow", has_text("Enlarge window") && !ui_find(&b.ui, BROWSER_SELECT, 0));
    browser_update(&b, &list, tab, 960, 264, false);
    check("too short", has_text("Enlarge window") && b.ui.focus < 0);
    check("zero extent", !browser_update(&b, &list, enter, 0, 0, false));
    frame(&list, press(40, 120));
    check("restore ignores stale press", !b.activated && b.selected == items + 2);
    frame(&list, press(40, 234));
    check("regular row", b.activated && b.selected == items + 3);
    list.count = 0;
    browser_update(&b, &list, enter, 960, 540, true);
    check("empty refresh clears selection", has_text("No assets found") && !b.selected &&
          !b.activated && b.ui.focus < 0 && b.ui.capture < 0);
    frame(&list, tab);
    check("empty has no controls", b.ui.focus == -1);
    browser_update(&b, NULL, press(40, 120), 960, 540, true);
    check("failure distinct from empty", has_text("Cannot read project assets") &&
          !has_text("No assets found") && !b.selected);
    list.count = 1;
    browser_update(&b, &list, enter, 960, 540, true);
    frame(&list, tab);
    frame(&list, tab);
    check("single row wraps over disabled controls", has_text("1 asset") && focused(BROWSER_SELECT, 0));
}

static void repeated_basenames(void) {
    catalog_item items[19];
    char paths[19][128];
    catalog list = {.items = items, .count = 19};
    for (size_t i = 0; i < list.count; ++i) {
        snprintf(paths[i], sizeof paths[i],
                 "/game/levels/forest/very-long-directory-name/set-%02zu/meshes/marker.omesh", i);
        items[i] = (catalog_item){.kind = ASSET_MESH, .path = paths[i], .label = paths[i] + 6};
    }
    const viewport_input prev = press(60, 500);
    const viewport_input next = press(400, 500);
    const viewport_input tab = {.tab = true};
    const viewport_input enter = {.enter = true};
    browser_update(&b, &list, next, 960, 540, true);
    frame(&list, prev);
    check("stop at first page", has_text("Page 1 / 3") && !b.activated);
    frame(&list, next);
    check("forward", has_text("Page 2 / 3"));
    frame(&list, next);
    frame(&list, next);
    check("stop at final page", has_text("Page 3 / 3") && !ui_find(&b.ui, BROWSER_SELECT, 3));
    const ui_item *first = ui_find(&b.ui, BROWSER_SELECT, 0);
    const ui_item *second = ui_find(&b.ui, BROWSER_SELECT, 1);
    check("abbreviated rows can coincide", first && second && !strcmp(first->text, second->text) &&
          strstr(first->text, "...") && strstr(first->text, "marker.omesh"));
    const uint32_t background = fill(BROWSER_SELECT, 1);
    browser_error(&b, "See terminal for asset path", "Blender exited with an error");
    frame(&list, (viewport_input){.moved = true, .hover_x = 150, .hover_y = 158});
    check("hover reveals folder before activation", !b.selected && !b.activated &&
          !b.error && has_text(items[17].label + 34));
    frame(&list, press(150, 158));
    const catalog_item *clicked = b.selected;
    check("mouse retains full path", b.activated && clicked == items + 17 &&
          !strcmp(clicked->path, paths[17]) && strlen(clicked->label) > UI_LABEL_BYTES);
    verify_output(462, 530, 2);
    frame(&list, prev);
    check("page change keeps selection", !b.activated && b.selected == clicked && has_text("Page 2 / 3"));
    frame(&list, next);
    check("selected row still highlighted", fill(BROWSER_SELECT, 1) != background);
    browser_update(&b, &list, enter, 960, 540, true);
    check("reopen at start", has_text("Page 1 / 3") && !b.selected && !b.activated);
    const uint32_t button = fill(BROWSER_NEXT, 0);
    for (int i = 0; i < 9; ++i) {
        frame(&list, tab);
    }
    check("Tab highlights Next", focused(BROWSER_NEXT, 0) && fill(BROWSER_NEXT, 0) != button);
    frame(&list, enter);
    check("retain available Next", focused(BROWSER_NEXT, 0) && has_text("Page 2 / 3"));
    frame(&list, enter);
    frame(&list, enter);
    check("disabled Next cannot activate a row", has_text("Page 3 / 3") && !b.activated && !b.selected);
    frame(&list, tab);
    frame(&list, tab);
    frame(&list, enter);
    check("Enter reaches same file", b.activated && b.selected == clicked);
    frame(&list, tab);
    frame(&list, tab);
    check("Tab to Prev", focused(BROWSER_PREV, 0));
    frame(&list, enter);
    check("keyboard back", has_text("Page 2 / 3") && !b.activated);
    list.count = 16;
    browser_update(&b, &list, next, 960, 540, true);
    frame(&list, next);
    frame(&list, next);
    check("no empty page after full one", has_text("Page 2 / 2") && ui_find(&b.ui, BROWSER_SELECT, 7));
}

static void large_catalog(void) {
    static catalog_item items[65537];
    static char paths[65537][32];
    const catalog list = {.items = items, .count = 65537};
    for (size_t i = 0; i < list.count; ++i) {
        snprintf(paths[i], sizeof paths[i], "/game/art/%zu.glb", i);
        items[i] = (catalog_item){.kind = ASSET_GLB, .path = paths[i], .label = paths[i] + 6};
    }
    browser_update(&b, &list, (viewport_input){0}, 960, 540, true);
    check("large count", has_text("65537 assets") && has_text("Page 1 / 8193"));
    for (int i = 0; i < 8192; ++i) {
        frame(&list, press(400, 500));
    }
    frame(&list, press(40, 120));
    check("last row beyond 16 bits", b.activated && b.selected == items + 65536 &&
          has_text("art/65536.glb") && has_text("Page 8193 / 8193"));
    verify_output(462, 530, 2);
}

int main(void) {
    open_and_resize();
    repeated_basenames();
    large_catalog();
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
