#include "../src/ui/core.h"
#include "olivia.h"

#include <stdio.h>
#include <stdlib.h>

static ui_context ui;

int main(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        fputs("Usage: olivia_ui_check width height [button-id]\n", stderr);
        return EXIT_FAILURE;
    }
    const unsigned long w = strtoul(argv[1], NULL, 10);
    const unsigned long h = strtoul(argv[2], NULL, 10);
    if (!w || !h || w > 65535 || h > 65535) {
        return EXIT_FAILURE;
    }
    const ui_provider *game = olivia_ui_query(OLIVIA_UI_ABI);
    ui_error error = ui_validate(game);
    if (!error.reason) {
        error = ui_load(&ui, game->screen);
    }
    if (error.reason) {
        fprintf(stderr, "Game UI %u: %s\n", error.id, error.reason);
        return EXIT_FAILURE;
    }
    ui_layout(&ui, w, h, 1);
    olivia_frame(0, (input_sample){0}, w, h);
    if (argc == 4) {
        const ui_item *item = ui_find(&ui, strtoul(argv[3], NULL, 10), 0);
        if (!item || !item->node.action || !item->clip.width || !item->clip.height) {
            fprintf(stderr, "Game UI %s: no visible button\n", argv[3]);
            return EXIT_FAILURE;
        }
        const ui_rect r = item->clip;
        const ui_action action = ui_route(&ui, (ui_input){
            .pressed = true, .released = true, .press_x = r.x + r.width / 2,
            .press_y = r.y + r.height / 2,
        });
        if (action.id != item->node.id || action.object) {
            fprintf(stderr, "Game UI %s: button is obscured\n", argv[3]);
            return EXIT_FAILURE;
        }
        game->act(NULL, action);
        printf("clicked=%u action=%u\n", action.id, action.code);
    }
    ui_read(&ui, game, NULL);
    const char *roles[] = {"column", "row", "layer", "label", "number", "button"};
    for (size_t i = 0; i < ui.count; ++i) {
        const ui_item *item = &ui.items[i];
        const ui_rect b = item->bounds, c = item->clip;
        printf("id=%u object=%u %s text='%s' bounds=%d,%d,%d,%d clip=%d,%d,%d,%d focus=%d action=%u\n",
               item->node.id, item->node.object, roles[item->node.kind], item->text,
               b.x, b.y, b.width, b.height, c.x, c.y, c.width, c.height, ui.focus == (int)i,
               item->node.action);
    }
    return EXIT_SUCCESS;
}
