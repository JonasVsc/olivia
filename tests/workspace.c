#include "workspace.h"
#include "../src/scene_file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static workspace editor;
static int failures, scans;
static catalog_item rows[] = {
    {.kind = ASSET_MESH, .label = "marker.omesh"},
    {.kind = ASSET_SCENE, .label = "marker.oscene"},
};

static void check(const char *name, int got, int expected) {
    if (got != expected) {
        fprintf(stderr, "%s: expected %d, got %d\n", name, expected, got);
        ++failures;
    }
}

// Keep this integration test independent of the filesystem and Blender.
bool catalog_load(catalog *list, const char *manifest) {
    check("manifest", strcmp(manifest, "project"), 0);
    ++scans;
    *list = (catalog){.items = rows, .count = 2};
    return true;
}

scene_file_result scene_file_save_checked(const scene *model, const char *path,
                                          const unsigned char *previous, size_t size) {
    (void)model;
    (void)path;
    (void)previous;
    (void)size;
    check("unexpected save", 1, 0);
    return SCENE_FILE_ERROR;
}

static viewport_input click(int x, int y) {
    return (viewport_input){.pressed = true, .press_x = x, .press_y = y,
                            .released = true, .x = x, .y = y};
}

static viewport_input update(scene *s, viewport_input input, int width, int height) {
    const viewport_input result = workspace_update(&editor, input, width, height,
                                                   s, "scene", !s, "project");
    const ui_output *out = workspace_draw(&editor);
    check("workspace draws", out && out->count && out->count <= UI_MAX_QUADS, true);
    if (out) {
        for (uint32_t i = 0; i < out->count; ++i) {
            const ui_rect r = out->quads[i].bounds;
            if (r.x < 0 || r.y < 0 || r.x + r.width > width || r.y + r.height > height) {
                check("window bounds", i, -1);
                break;
            }
        }
    }
    return result;
}

static viewport_input frame(scene *s, viewport_input input) {
    return update(s, input, 960, 540);
}

static void scene_editor(void) {
    scene s = {
        .asset = "marker", .mesh = 25, .count = 3,
        .nodes = {
            {13, 0, "Root", {{0}, 1}, {{0}, 1}},
            {7, 13, "Offset", {{0.2f}, 1}, {{0.2f}, 1}},
            {25, 13, "Marker", {{0}, 1}, {{0}, 1}},
        },
    };
    const viewport_input idle = {0};
    frame(&s, click(150, 408));
    check("discard opening click", editor.content.activated, false);
    check("viewport origin", editor.viewport.x, 214);
    check("viewport below header", editor.viewport.y, 64);
    check("viewport width", editor.viewport.width, 424);
    check("viewport height", editor.viewport.height, 298);
    const uint32_t generation = editor.output.generation;
    frame(&s, idle);
    check("idle output reused", editor.output.generation == generation, true);
    check("no rescan on idle", scans, 1);
    frame(&s, (viewport_input){.tab = true});
    frame(&s, (viewport_input){.enter = true});
    check("only browser activates", editor.content.activated && !editor.inspector.dirty, true);
    frame(&s, click(300, 48));
    frame(&s, (viewport_input){.tab = true});
    frame(&s, (viewport_input){.enter = true});
    check("viewport retains keyboard focus", editor.focus, DOCK_VIEWPORT);
    check("viewport keys never launch Blender", editor.content.activated, false);
    frame(&s, click(100, 382));
    frame(&s, (viewport_input){.tab = true});
    update(&s, (viewport_input){.cancel = true}, 1000, 540);
    update(&s, (viewport_input){.enter = true}, 1000, 540);
    check("resize with focus loss cancels browser", editor.content.activated, false);
    update(&s, click(50, 45), 1000, 540);
    update(&s, (viewport_input){.tab = true}, 1000, 540);
    update(&s, (viewport_input){.cancel = true}, 960, 550);
    update(&s, (viewport_input){.enter = true}, 960, 550);
    check("resize with focus loss cancels tree", editor.inspector.selected, 25);
    frame(&s, idle);
    check("tree press stays out of viewport", frame(&s, click(40, 120)).pressed, false);
    check("tree selects by ID", editor.inspector.selected, 7);
    frame(&s, click(930, 165));
    check("edit selected group", s.nodes[1].local.position[0] == 0.25f, true);
    check("edit never opens Blender", editor.content.activated, false);
    frame(&s, click(100, 382));
    frame(&s, (viewport_input){.tab = true});
    check("title focuses browser without launching", !editor.content.activated &&
          editor.content.ui.focus >= 0 && editor.inspector.ui.focus < 0, true);
    frame(&s, (viewport_input){.enter = true});
    check("Enter only reaches browser", editor.content.activated &&
          s.nodes[1].local.position[0] == 0.25f, true);
    frame(&s, (viewport_input){.panel = true, .pressed = true, .press_x = 150, .press_y = 408});
    check("close inspector consumes click", editor.content.activated, false);
    check("browser stays open", editor.docks.open[DOCK_BROWSER], true);
    frame(&s, (viewport_input){.panel = true});
    check("pending selection survives", editor.inspector.selected == 7 && editor.inspector.dirty, true);

    frame(&s, (viewport_input){.pressed = true, .held = true, .press_x = 40, .press_y = 44,
                               .x = 800, .y = 100});
    check("swap preview", editor.preview.x, 644);
    frame(&s, (viewport_input){.released = true, .x = 800, .y = 100});
    check("tree moved", editor.docks.right, DOCK_OUTLINER);
    check("drop does not select row", editor.inspector.selected, 7);
    frame(&s, click(700, 82));
    check("hit translated tree", editor.inspector.selected, 13);
    check("Play request", frame(&s, click(900, 15)).toggle, true);
    frame(&s, (viewport_input){.toggle = true, .pressed = true, .press_x = 150, .press_y = 408});
    check("return consumes click", editor.content.activated, false);
    check("return keeps layout", editor.docks.right, DOCK_OUTLINER);
    check("return keeps changes", editor.inspector.dirty, true);
    for (int i = 0; i < 4; ++i) {
        frame(&s, click(945, 50));
    }
    for (dock_panel i = DOCK_VIEWPORT; i < DOCK_COUNT; ++i) {
        check("closed independently", editor.docks.open[i], false);
    }
    check("no hidden viewport", frame(&s, click(480, 270)).pressed, false);
    check("no game area", editor.viewport.width, 0);
    frame(&s, click(48, 18));
    check("restore viewport alone", editor.viewport.width, 960);
    frame(&s, click(170, 18));
    frame(&s, click(300, 18));
    frame(&s, click(490, 18));
    check("reopen scans once", scans, 2);
    check("restored previous slot", editor.docks.right, DOCK_OUTLINER);
    frame(&s, click(700, 18));
    check("reset restores left", editor.docks.left, DOCK_OUTLINER);
    check("reset keeps changes", editor.inspector.dirty, true);
    update(&s, click(45, 65), 478, 370);
    check("compact layout", editor.docks.layout.crowded, false);
    check("compact asset controls", ui_find(&editor.content.ui, BROWSER_SELECT, 0) != NULL, true);
    update(&s, idle, 320, 200);
    check("insufficient space", editor.docks.layout.crowded, true);
    update(&s, click(30, 18), 320, 200);
    check("small toolbar still works", editor.docks.open[DOCK_VIEWPORT], false);
}

static void minimal_game(void) {
    memset(&editor, 0, sizeof editor);
    frame(NULL, (viewport_input){0});
    check("no scene inspector", editor.docks.open[DOCK_INSPECTOR], false);
    check("triangle listed", !strcmp(editor.inspector.tree.items[2].text, "Triangle"), true);
    viewport_input drag = click(587, 213);
    drag.x = 437;
    const viewport_input view = frame(NULL, drag);
    check("viewport only", view.pressed && view.released && !editor.content.activated, true);
    check("local press", view.press_x, 373);
    check("local release", view.x, 223);
    check("local height", view.y, 149);
    check("browser press stays local", frame(NULL, click(150, 408)).pressed, false);
    check("asset activation", editor.content.activated, true);
    check("Play skips previous action", frame(NULL, click(900, 15)).toggle && !editor.content.activated, true);
    frame(NULL, (viewport_input){.toggle = true});
    frame(NULL, (viewport_input){.pressed = true, .held = true, .press_x = 210, .press_y = 80,
                                 .x = 260, .y = 80});
    check("live divider", editor.viewport.x, 264);
    frame(NULL, (viewport_input){.cancel = true});
    check("cancel divider", editor.viewport.x, 214);
}

int main(void) {
    scene_editor();
    minimal_game();
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
