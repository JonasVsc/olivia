#include "dock.h"

#include <stdio.h>
#include <stdlib.h>

static int failures;
static const ui_rect area = {0, 36, 960, 504};

static void check(const char *name, int got, int expected) {
    if (got != expected) {
        fprintf(stderr, "%s: expected %d, got %d\n", name, expected, got);
        ++failures;
    }
}

static viewport_input press(int x, int y) {
    return (viewport_input){.pressed = true, .held = true, .press_x = x, .press_y = y,
                            .x = x, .y = y};
}

static viewport_input drop(int x, int y, int dest_x, int dest_y) {
    return (viewport_input){.pressed = true, .released = true, .press_x = x, .press_y = y,
                            .x = dest_x, .y = dest_y};
}

static void verify_layout(const dock *d) {
    ui_rect regions[8];
    size_t count = 0;
    int pixels = 0;
    check("room for panels", d->layout.crowded, false);
    for (dock_panel i = DOCK_VIEWPORT; i < DOCK_COUNT; ++i) {
        const ui_rect frame = d->layout.frame[i];
        check("visible frame", frame.width && frame.height > DOCK_HEADER, d->open[i]);
        if (frame.width) {
            regions[count++] = frame;
        }
        if (d->layout.divider[i].width) {
            regions[count++] = d->layout.divider[i];
        }
    }
    for (size_t i = 0; i < count; ++i) {
        const ui_rect r = regions[i];
        check("start inside", dock_contains(area, r.x, r.y), true);
        check("end inside", dock_contains(area, r.x + r.width - 1, r.y + r.height - 1), true);
        pixels += r.width * r.height;
        for (size_t j = 0; j < i; ++j) {
            const ui_rect b = regions[j];
            check("no overlap", r.x < b.x + b.width && r.y < b.y + b.height &&
                  b.x < r.x + r.width && b.y < r.y + r.height, false);
        }
    }
    check("work area filled", pixels, count ? area.width * area.height : 0);
}

static void visibility(void) {
    dock d;
    for (int mask = 0; mask < 16; ++mask) {
        dock_reset(&d, true);
        for (dock_panel i = DOCK_VIEWPORT; i < DOCK_COUNT; ++i) {
            if (mask & (1 << (i - 1))) {
                dock_toggle(&d, i);
            }
        }
        dock_update(&d, area, (viewport_input){0});
        verify_layout(&d);
    }
    dock_toggle(&d, DOCK_VIEWPORT);
    dock_update(&d, area, (viewport_input){0});
    check("single viewport fills", dock_body(d.layout.frame[DOCK_VIEWPORT]).height, 476);
    check("close consumes press", dock_update(&d, area, press(950, 50)), true);
    check("closed last", d.open[DOCK_VIEWPORT], false);
    check("close owns hold", dock_update(&d, area, (viewport_input){.held = true}), true);
    check("close owns release", dock_update(&d, area, (viewport_input){.released = true}), true);
    dock_reset(&d, false);
    dock_update(&d, area, (viewport_input){0});
    check("no inspector", d.open[DOCK_INSPECTOR], false);
    verify_layout(&d);
}

static void docking(void) {
    dock d;
    dock_reset(&d, true);
    check("ignore resize click", dock_update(&d, area, press(20, 40)), true);
    check("no stale drag", d.moving, DOCK_NONE);
    check("first body pixel", dock_update(&d, area, press(20, 64)), false);
    check("title press", dock_update(&d, area, press(20, 63)), true);
    check("dragging tree", d.moving, DOCK_OUTLINER);
    dock_update(&d, area, (viewport_input){.held = true, .x = 740, .y = 100});
    check("preview", d.preview.x, 644);
    check("no early docking", d.left, DOCK_OUTLINER);
    dock_update(&d, area, (viewport_input){.cancel = true, .released = true, .x = 740, .y = 100});
    check("cancel", d.left, DOCK_OUTLINER);
    check("dismiss preview", d.preview.width, 0);
    dock_update(&d, area, drop(20, 42, 960, 65));
    check("outside release", d.left, DOCK_OUTLINER);
    check("batched drop", dock_update(&d, area, drop(20, 42, 740, 100)), true);
    check("swapped left", d.left, DOCK_INSPECTOR);
    check("swapped right", d.right, DOCK_OUTLINER);
    dock_update(&d, area, drop(300, 42, 200, 400));
    check("viewport moved", d.bottom, DOCK_VIEWPORT);
    check("browser in center", d.center, DOCK_BROWSER);
    verify_layout(&d);
    dock_update(&d, (ui_rect){0, 36, 960, 340}, (viewport_input){0});
    check("fit two browser columns", d.layout.frame[DOCK_BROWSER].width, 472);
    dock_update(&d, area, (viewport_input){0});
    check("restore preferred size", d.layout.frame[DOCK_BROWSER].width, 424);
    dock_toggle(&d, DOCK_INSPECTOR);
    dock_update(&d, area, drop(700, 42, 10, 180));
    check("dock into hidden slot", d.left, DOCK_OUTLINER);
    check("keep closed", d.open[DOCK_INSPECTOR], false);
    dock_toggle(&d, DOCK_INSPECTOR);
    dock_update(&d, area, (viewport_input){0});
    check("reopen at new position", d.layout.frame[DOCK_INSPECTOR].x, 644);
    verify_layout(&d);
}

static void dividers(void) {
    dock d;
    dock_reset(&d, true);
    const ui_rect narrow = {0, 36, 478, 504};
    dock_update(&d, narrow, (viewport_input){0});
    dock_update(&d, narrow, drop(309, 90, 309, 90));
    dock_update(&d, area, (viewport_input){0});
    check("stationary click keeps width", d.layout.frame[DOCK_INSPECTOR].width, 316);
    check("divider press", dock_update(&d, area, press(210, 90)), true);
    dock_update(&d, area, (viewport_input){.held = true, .x = 260, .y = 120});
    check("live resize", d.layout.frame[DOCK_OUTLINER].width, 258);
    dock_update(&d, area, (viewport_input){.cancel = true});
    check("restore width", d.layout.frame[DOCK_OUTLINER].width, 208);
    dock_update(&d, area, drop(640, 120, 1000, 120));
    check("minimum right width", d.layout.frame[DOCK_INSPECTOR].width, 166);
    dock_update(&d, area, drop(200, 364, 200, -1));
    check("minimum top height", d.layout.frame[DOCK_VIEWPORT].height, 186);
    dock_update(&d, area, drop(210, 120, 2000, 120));
    check("minimum center width", d.layout.frame[DOCK_VIEWPORT].width, 144);
    verify_layout(&d);
    dock_update(&d, area, press(20, 50));
    dock_update(&d, (ui_rect){0, 0, 300, 200}, (viewport_input){.held = true});
    check("resize ends drag", d.moving, DOCK_NONE);
    check("cannot fit", d.layout.crowded, true);
    check("no partial frame", d.layout.frame[DOCK_OUTLINER].width, 0);
    dock_update(&d, area, (viewport_input){0});
    check("recover width", d.layout.frame[DOCK_VIEWPORT].width, 144);
    verify_layout(&d);
}

int main(void) {
    visibility();
    docking();
    dividers();
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
