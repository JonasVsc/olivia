#include "hud.h"
#include "ui.h"

enum { HUD_ROOT = 1, HUD_ANGLE = 2, HUD_RESET = 3 };
enum { VIEW_AZIMUTH = 1, VIEW_ELEVATION = 2 };
enum { VIEW_RESET = 1 };

static const ui_node hud[] = {
    {.id = HUD_ROOT, .kind = UI_COLUMN, .style = UI_PANEL,
     .x = 12, .y = 12, .width = 232, .height = 120, .padding = 10, .gap = 6},
    {.id = HUD_ANGLE, .parent = HUD_ROOT, .kind = UI_NUMBER,
     .label = "Azimuth", .value = VIEW_AZIMUTH, .align = UI_CENTER},
    {.id = HUD_RESET, .parent = HUD_ROOT, .kind = UI_BUTTON,
     .label = "Reset view", .action = VIEW_RESET, .align = UI_CENTER},
};

static void read_camera(const void *state, int32_t *values) {
    viewer_angles(state, &values[VIEW_AZIMUTH - 1], &values[VIEW_ELEVATION - 1]);
}

static void act(void *state, ui_action action) {
    if (action.code == VIEW_RESET) {
        viewer_reset(state);
    }
}

const ui_provider *olivia_ui_query(uint32_t abi) {
    static const ui_provider provider = {
        .abi = OLIVIA_UI_ABI,
        .screen = {hud, sizeof hud / sizeof *hud, 2},
        .read = read_camera, .act = act,
    };
    return abi == OLIVIA_UI_ABI ? &provider : NULL;
}
