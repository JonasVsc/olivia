#ifndef OLIVIA_LAUNCHER_SCREEN_H
#define OLIVIA_LAUNCHER_SCREEN_H

#include "launcher.h"
#include "../ui/controls.h"

// Both hosts use logical client pixels and line deltas.
enum {
    SCREEN_WIDTH = 840, SCREEN_HEIGHT = 610,
    SCREEN_MIN_WIDTH = 460, SCREEN_MIN_HEIGHT = 530,
    SCREEN_WHEEL_LINES = 3, SCREEN_TIMER_MS = 75,
};

enum {
    SCREEN_FOLDER = 1, SCREEN_CHOOSE, SCREEN_EXISTING, SCREEN_LIST, SCREEN_SELECTION,
    SCREEN_OPEN, SCREEN_TRASH, SCREEN_NAME, SCREEN_CREATE, SCREEN_DESTINATION,
    SCREEN_STATUS, SCREEN_RETRY, SCREEN_LOG,
};

typedef struct launcher_event {
    enum {
        SCREEN_RESIZE, SCREEN_FOCUS, SCREEN_BLUR, SCREEN_MOVE, SCREEN_DOWN, SCREEN_UP,
        SCREEN_WHEEL, SCREEN_KEY, SCREEN_TEXT, SCREEN_TIMER, SCREEN_CLOSE
    } kind;
    uint32_t width, height;
    int x, y, dx, dy;
    ui_key key;
    bool shift, ctrl, repeat;
    const char *text;
    size_t length;
} launcher_event;

typedef struct launcher_result {
    bool redraw, hide, quit;
} launcher_result;

typedef struct launcher_screen {
    ui_context ui;
    launcher *app;
    ui_metrics font;
    ui_edit edit;
    ui_scroll list, folder, selection, destination, status, log;
    char name[PATH_BYTES], preview[PATH_BYTES];
    char message[3 * ERROR_BYTES], output[3 * LAUNCHER_LOG_BYTES];
    int row_height;
    size_t pressed_row;
    uint32_t enabled, restore;
    bool dispatching, closing, blurred;
} launcher_screen;

// UI thread only. The host owns the screen, controller, owner window and
// font context through quit. Stop the controller only after an idle quit.
// Supply the initial size and any size or font change with SCREEN_RESIZE.
[[nodiscard]] bool launcher_screen_init(launcher_screen *s, launcher *app, ui_metrics font);
// Query before requesting clipboard text. Only the focused edit accepts it.
bool launcher_screen_accepts_text(const launcher_screen *s);
// Send events in order. Use logical client pixels, wheel lines positive
// right/down, borrowed committed UTF-8 bytes and a 75 ms timer. On hide,
// keep the owner alive and keep sending timers until quit.
launcher_result launcher_screen_event(launcher_screen *s, launcher_event event);
// Call on exposure or redraw. Painter callbacks must not reenter the screen.
void launcher_screen_paint(launcher_screen *s, ui_painter painter);

#endif
