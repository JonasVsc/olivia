#include "screen.h"

#include <string.h>

enum {
    WINDOW = SCREEN_LOG + 1, FOLDER_ROW, PROJECTS_ROW, SELECTION_ROW, NAME_ROW,
    DESTINATION_ROW, STATUS_ROW, FOLDER_TITLE, PROJECTS_TITLE, SELECTION_TITLE,
    NAME_TITLE, DESTINATION_TITLE,
};

static const char *const titles[] = {
    [FOLDER_TITLE] = "Folder", [PROJECTS_TITLE] = "Projects",
    [SELECTION_TITLE] = "Selection", [NAME_TITLE] = "New project",
    [DESTINATION_TITLE] = "Destination", [SCREEN_CHOOSE] = "Choose projects folder…",
    [SCREEN_EXISTING] = "Open existing…", [SCREEN_TRASH] = "Delete project…",
    [SCREEN_OPEN] = "Open", [SCREEN_CREATE] = "Create", [SCREEN_RETRY] = "Retry",
};

static uint32_t bit(uint32_t id) {
    return 1u << id;
}

static uint32_t enabled(const launcher_view *v, bool valid) {
    uint32_t mask = bit(SCREEN_STATUS) | bit(SCREEN_LOG);
    if (*v->root) {
        mask |= bit(SCREEN_FOLDER);
    }
    if (*v->path) {
        mask |= bit(SCREEN_SELECTION);
    }
    if (valid) {
        mask |= bit(SCREEN_DESTINATION);
    }
    if (!v->busy) {
        mask |= bit(SCREEN_CHOOSE) | bit(SCREEN_EXISTING);
        if (*v->root) {
            mask |= bit(SCREEN_LIST) | bit(SCREEN_NAME);
        }
        if (valid) {
            mask |= bit(SCREEN_CREATE);
        }
        if (v->selected < v->count) {
            mask |= bit(SCREEN_OPEN);
            if (v->can_delete) {
                mask |= bit(SCREEN_TRASH);
            }
        }
        if (v->retry) {
            mask |= bit(SCREEN_RETRY);
        }
    }
    return mask;
}

static ui_node row(uint32_t id, int height) {
    return (ui_node){.id = id, .parent = WINDOW, .kind = UI_ROW, .gap = 8, .height = height};
}

static ui_node control(uint32_t mask, uint32_t id, uint32_t parent, int width) {
    const bool active = (mask & bit(id)) != 0;
    const bool button = id <= SCREEN_LOG && titles[id];
    const bool primary = id == SCREEN_OPEN || id == SCREEN_CREATE;
    return (ui_node){
        .id = id, .parent = parent, .width = width,
        .kind = active ? UI_BUTTON : UI_LABEL, .action = active ? id : 0,
        .style = id > SCREEN_LOG ? UI_MUTED : UI_FIELD,
        .background = active && button ? (primary ? 0xff116c68 : 0xff33465e) : 0,
        .foreground = active ? 0xfff1f6fc : 0xff9bafc5,
        .align = button ? UI_CENTER : UI_START,
    };
}

static int label_width(ui_metrics font, uint32_t id) {
    const int width = font.width(font.context, titles[id], strlen(titles[id]));
    return width >= 0 && width <= 65535 - 24 ? width + 24 : -1;
}

// One tree in paint and tab order. The list and log share the free height.
// All glyphs use the host font, including the short button captions.
static bool compose(launcher_screen *s, uint32_t mask) {
    const int line = s->font.height(s->font.context);
    if (line < 1 || line > 65535 - 16) {
        return false;
    }
    s->row_height = line + 8;
    const int h = s->row_height + 8;
    const int name = label_width(s->font, NAME_TITLE);
    const int destination = label_width(s->font, DESTINATION_TITLE);
    const int label = name > destination ? name : destination;
    const int button = label_width(s->font, SCREEN_CREATE);
    const int choose = label_width(s->font, SCREEN_CHOOSE);
    const int trash = label_width(s->font, SCREEN_TRASH);
    const ui_node nodes[] = {
        {.id = WINDOW, .kind = UI_COLUMN, .style = UI_PANEL, .padding = 14, .gap = 8},
        row(FOLDER_ROW, h),
        control(mask, FOLDER_TITLE, FOLDER_ROW, label),
        control(mask, SCREEN_FOLDER, FOLDER_ROW, 0),
        control(mask, SCREEN_CHOOSE, FOLDER_ROW, choose),
        row(PROJECTS_ROW, h),
        control(mask, PROJECTS_TITLE, PROJECTS_ROW, 0),
        control(mask, SCREEN_EXISTING, PROJECTS_ROW, label_width(s->font, SCREEN_EXISTING)),
        control(mask, SCREEN_LIST, WINDOW, 0),
        row(SELECTION_ROW, h),
        control(mask, SELECTION_TITLE, SELECTION_ROW, label),
        control(mask, SCREEN_SELECTION, SELECTION_ROW, 0),
        control(mask, SCREEN_TRASH, SELECTION_ROW, trash),
        control(mask, SCREEN_OPEN, SELECTION_ROW, button),
        row(NAME_ROW, h),
        control(mask, NAME_TITLE, NAME_ROW, label),
        control(mask, SCREEN_NAME, NAME_ROW, 0),
        control(mask, SCREEN_CREATE, NAME_ROW, button),
        row(DESTINATION_ROW, h),
        control(mask, DESTINATION_TITLE, DESTINATION_ROW, label),
        control(mask, SCREEN_DESTINATION, DESTINATION_ROW, 0),
        row(STATUS_ROW, h),
        control(mask, SCREEN_STATUS, STATUS_ROW, 0),
        control(mask, SCREEN_RETRY, STATUS_ROW, button),
        control(mask, SCREEN_LOG, WINDOW, 0),
    };
    const ui_screen screen = {nodes, sizeof nodes / sizeof *nodes, 0};
    if (ui_load(&s->ui, screen).reason) {
        return false;
    }
    s->enabled = mask;
    return true;
}

static ui_rect clip(const launcher_screen *s, uint32_t id) {
    return ui_find(&s->ui, id, 0)->clip;
}

static uint32_t target(const launcher_screen *s, int index) {
    return index >= 0 ? s->ui.items[index].node.action : 0;
}

bool launcher_screen_accepts_text(const launcher_screen *s) {
    return !s->dispatching && !s->closing && !s->blurred && target(s, s->ui.focus) == SCREEN_NAME;
}

static void focus(launcher_screen *s, const launcher_view *v) {
    if (s->blurred || !s->ui.width || !s->ui.height) {
        return;
    }
    if (s->ui.focus < 0 && !ui_focus(&s->ui, s->restore, 0)) {
        const uint32_t id = v->busy ? SCREEN_LOG : *v->root ? SCREEN_LIST : SCREEN_CHOOSE;
        ui_focus(&s->ui, id, 0);
    }
    s->restore = 0;
}

// No borrowed controller strings survive an event. The editable name and
// destination retain their original bytes. Repair diagnostics for display only.
static bool update(launcher_screen *s, uint32_t width, uint32_t height, bool resize,
                   bool reveal) {
    const launcher_view *v = launcher_read(s->app);
    const bool valid = launcher_destination(s->app, s->name, s->preview);
    if (!valid) {
        s->preview[0] = 0;
    }
    const uint32_t mask = enabled(v, valid);
    if ((resize || mask != s->enabled) && !compose(s, mask)) {
        return false;
    }
    ui_layout(&s->ui, width, height, 1);
    if (!width || !height) {
        return true;
    }
    focus(s, v);
    ui_scroll_rows(&s->list, clip(s, SCREEN_LIST), s->row_height, v->count, false);
    if (reveal && v->selected < v->count) {
        ui_reveal_row(&s->list, v->selected);
    }
    ui_edit_reveal(&s->edit, s->name, s->font, ui_inset(clip(s, SCREEN_NAME)).width);
    ui_scroll_text(&s->folder, ui_inset(clip(s, SCREEN_FOLDER)), s->font, v->root, false);
    ui_scroll_text(&s->selection, ui_inset(clip(s, SCREEN_SELECTION)), s->font, v->path, false);
    ui_scroll_text(&s->destination, ui_inset(clip(s, SCREEN_DESTINATION)), s->font, s->preview, false);
    ui_scroll_text(&s->status, ui_inset(clip(s, SCREEN_STATUS)), s->font, s->message, false);
    ui_scroll_text(&s->log, ui_inset(clip(s, SCREEN_LOG)), s->font, s->output, true);
    return true;
}

static void read_output(launcher_screen *s) {
    const launcher_view *v = launcher_read(s->app);
    ui_sanitize(s->message, v->status, strlen(v->status));
    ui_sanitize(s->output, v->log, strlen(v->log));
}

bool launcher_screen_init(launcher_screen *s, launcher *app, ui_metrics font) {
    if (!s || !app || !font.width || !font.height) {
        return false;
    }
    memset(s, 0, sizeof *s);
    s->app = app;
    s->font = font;
    read_output(s);
    return update(s, 0, 0, true, false);
}

static bool perform(launcher_screen *s, action command) {
    if (launcher_read(s->app)->busy) {
        return false;
    }
    ui_route(&s->ui, (ui_input){.released = true});
    char root[PATH_BYTES];
    if (command == CHOOSE) {
        const char *current = launcher_read(s->app)->root;
        memcpy(root, current, strlen(current) + 1);
    }
    launcher_action(s->app, command, command == CREATE ? s->name : NULL);
    const bool changed = command == CHOOSE && strcmp(root, launcher_read(s->app)->root);
    if (changed) {
        s->folder = s->list = (ui_scroll){0};
    }
    if (changed || command == CREATE) {
        s->name[0] = 0;
        s->edit = (ui_edit){0};
    }
    if (command != REFRESH) {
        s->selection = s->status = (ui_scroll){0};
    }
    read_output(s);
    return update(s, s->ui.width, s->ui.height, false, true);
}

static bool select_project(launcher_screen *s, size_t index) {
    const launcher_view *v = launcher_read(s->app);
    if (index >= v->count || v->busy) {
        return false;
    }
    launcher_select(s->app, index);
    s->selection = s->status = (ui_scroll){0};
    read_output(s);
    return update(s, s->ui.width, s->ui.height, false, true);
}

static bool activate(launcher_screen *s, uint32_t id) {
    // Controller command CHOOSE is zero. Only route nonzero core actions.
    switch (id) {
    case SCREEN_CHOOSE: return perform(s, CHOOSE);
    case SCREEN_EXISTING: return perform(s, EXISTING);
    case SCREEN_CREATE: return perform(s, CREATE);
    case SCREEN_OPEN: return perform(s, OPEN);
    case SCREEN_TRASH: return perform(s, TRASH);
    case SCREEN_RETRY: return perform(s, RETRY);
    case SCREEN_LIST: return (s->enabled & bit(SCREEN_OPEN)) && perform(s, OPEN);
    case SCREEN_NAME: return (s->enabled & bit(SCREEN_CREATE)) && perform(s, CREATE);
    default: return false;
    }
}

static bool scroll(launcher_screen *s, uint32_t id, launcher_event e) {
    ui_scroll *position;
    switch (id) {
    case SCREEN_LIST:
        ui_scroll_by(&s->list, e.dy);
        return true;
    case SCREEN_FOLDER: position = &s->folder; break;
    case SCREEN_SELECTION: position = &s->selection; break;
    case SCREEN_DESTINATION: position = &s->destination; break;
    case SCREEN_STATUS: position = &s->status; break;
    case SCREEN_LOG: position = &s->log; break;
    default: return false;
    }
    if (!e.dx && (e.shift || (id != SCREEN_LOG && !position->last))) {
        e.dx = e.dy;
        e.dy = 0;
    }
    ui_scroll_move(position, e.key, e.ctrl, e.dx, e.dy);
    return update(s, s->ui.width, s->ui.height, false, false);
}

static bool keyboard(launcher_screen *s, launcher_event e) {
    ui_context *ui = &s->ui;
    const uint32_t id = target(s, ui->focus);
    if (e.kind == SCREEN_TEXT) {
        if (id != SCREEN_NAME || !ui_insert(&s->edit, s->name, sizeof s->name, e.text, e.length)) {
            return false;
        }
        return update(s, ui->width, ui->height, false, false);
    }
    if (e.key == UI_KEY_TAB) {
        ui_route(ui, (ui_input){.tab = true, .reverse = e.shift, .released = true});
        return true;
    }
    if (e.key == UI_KEY_ENTER || (e.key == UI_KEY_SPACE && id != SCREEN_NAME && id != SCREEN_LIST)) {
        return !e.repeat && activate(s, ui_route(ui, (ui_input){.enter = true}).code);
    }
    if (id == SCREEN_NAME) {
        return ui_edit_key(&s->edit, s->name, e.key, e.shift, e.ctrl) &&
               update(s, ui->width, ui->height, false, false);
    }
    if (id == SCREEN_LIST) {
        const launcher_view *v = launcher_read(s->app);
        return select_project(s, ui_list_key(s->list, v->count, v->selected, e.key));
    }
    return scroll(s, id, e);
}

static size_t row_at(const launcher_screen *s, int y) {
    return ui_row_at(s->list, clip(s, SCREEN_LIST), s->row_height, launcher_read(s->app)->count, y);
}

static bool pointer(launcher_screen *s, launcher_event e) {
    ui_context *ui = &s->ui;
    const int capture = ui->capture;
    const int hot = ui->hot;
    const uint32_t previous = target(s, ui->focus);
    const ui_action hit = ui_route(ui, (ui_input){
        .x = e.x, .y = e.y, .moved = true,
        .press_x = e.x, .press_y = e.y, .pressed = e.kind == SCREEN_DOWN,
        .released = e.kind == SCREEN_UP || e.kind == SCREEN_WHEEL,
    });
    if (e.kind == SCREEN_DOWN && !hit.code) {
        // Clicking a disabled control must not interrupt name editing.
        ui_focus(ui, previous, 0);
    } else if (e.kind == SCREEN_WHEEL) {
        scroll(s, target(s, ui->hot), e);
    } else if (hit.code == SCREEN_LIST) {
        s->pressed_row = row_at(s, e.y);
    } else if (hit.code == SCREEN_NAME ||
               (e.kind == SCREEN_MOVE && target(s, capture) == SCREEN_NAME)) {
        const ui_rect area = ui_inset(clip(s, SCREEN_NAME));
        const int x = e.x < 0 ? -s->edit.scroll : e.x - area.x;
        ui_edit_click(&s->edit, s->name, s->font, x, e.shift || e.kind == SCREEN_MOVE);
        ui_edit_reveal(&s->edit, s->name, s->font, area.width);
    } else if (e.kind == SCREEN_MOVE) {
        return ui->hot != hot;
    } else if (e.kind == SCREEN_UP && capture >= 0 && ui->hot == capture) {
        const uint32_t id = target(s, capture);
        if (id == SCREEN_LIST && s->pressed_row == row_at(s, e.y)) {
            select_project(s, s->pressed_row);
        } else if (id != SCREEN_LIST && id != SCREEN_NAME) {
            activate(s, id);
        }
    }
    return true;
}

static bool dispatch(launcher_screen *s, launcher_event e) {
    ui_context *ui = &s->ui;
    switch (e.kind) {
    case SCREEN_RESIZE:
        if ((!e.width || !e.height) && ui->focus >= 0) {
            s->restore = target(s, ui->focus);
        }
        return update(s, e.width, e.height, true, true);
    case SCREEN_BLUR:
        s->blurred = true;
        if (ui->focus >= 0) {
            s->restore = target(s, ui->focus);
        }
        ui_route(ui, (ui_input){.cancel = true});
        return true;
    case SCREEN_FOCUS:
        s->blurred = false;
        if (!launcher_read(s->app)->busy) {
            return perform(s, REFRESH);
        }
        focus(s, launcher_read(s->app));
        return true;
    case SCREEN_TIMER:
        if (!launcher_read(s->app)->busy || !launcher_tick(s->app)) {
            return false;
        }
        read_output(s);
        return update(s, ui->width, ui->height, false, !launcher_read(s->app)->busy);
    case SCREEN_TEXT:
    case SCREEN_KEY:
        return !s->blurred && ui->width && ui->height && keyboard(s, e);
    case SCREEN_DOWN:
    case SCREEN_UP:
    case SCREEN_MOVE:
    case SCREEN_WHEEL:
        return !s->blurred && ui->width && ui->height && pointer(s, e);
    default:
        return false;
    }
}

launcher_result launcher_screen_event(launcher_screen *s, launcher_event e) {
    // Native dialogs may pump the same thread's event loop.
    if (s->dispatching || (s->closing && e.kind != SCREEN_TIMER)) {
        return (launcher_result){0};
    }
    if (e.kind == SCREEN_CLOSE) {
        s->closing = true;
        const bool busy = launcher_read(s->app)->busy;
        return (launcher_result){.hide = busy, .quit = !busy};
    }
    s->dispatching = true;
    const bool redraw = dispatch(s, e);
    s->dispatching = false;
    return (launcher_result){.redraw = redraw && !s->closing,
                             .quit = s->closing && !launcher_read(s->app)->busy};
}

static const char *project_name(const void *app, size_t index) {
    return launcher_name(app, index);
}

static void paint_control(const launcher_screen *s, const ui_item *item, ui_painter p) {
    const launcher_view *v = launcher_read(s->app);
    const ui_rect area = ui_inset(item->clip);
    const uint32_t color = item->node.foreground;
    const uint32_t id = item->node.id;
    const char *text = titles[id];
    int offset = 0;
    switch (id) {
    case SCREEN_LIST:
        ui_draw_list(p, s->font, item->clip, s->row_height, s->list, v->count,
                     v->selected, project_name, s->app);
        return;
    case SCREEN_NAME:
        ui_draw_edit(p, s->font, area, s->name, color, s->edit,
                     target(s, s->ui.focus) == SCREEN_NAME);
        return;
    case SCREEN_LOG:
        ui_draw_lines(p, s->font, area, s->output, color, s->log);
        return;
    case SCREEN_STATUS:
        if (strpbrk(s->message, "\r\n")) {
            ui_draw_lines(p, s->font, area, s->message, color, s->status);
            return;
        }
        text = s->message;
        offset = s->status.x;
        break;
    case SCREEN_FOLDER:
        text = v->root;
        offset = s->folder.x;
        break;
    case SCREEN_SELECTION:
        text = v->path;
        offset = s->selection.x;
        break;
    case SCREEN_DESTINATION:
        text = *s->name && !*s->preview ? "Enter a valid project folder name." : s->preview;
        offset = s->destination.x;
        break;
    default:
        break;
    }
    if (text) {
        ui_draw_line(p, s->font, area, text, color, item->node.align == UI_CENTER, offset);
    }
}

void launcher_screen_paint(launcher_screen *s, ui_painter painter) {
    const ui_output *out = s->dispatching ? NULL : ui_draw(&s->ui, NULL);
    if (!out) {
        return;
    }
    for (size_t i = 0; i < s->ui.count; ++i) {
        const ui_item *item = &s->ui.items[i];
        for (uint32_t j = 0; j < item->length; ++j) {
            const ui_quad *quad = &out->quads[item->first + j];
            painter.fill(painter.context, quad->bounds, quad->color);
        }
        if (item->clip.width && item->clip.height) {
            paint_control(s, item, painter);
        }
    }
}
