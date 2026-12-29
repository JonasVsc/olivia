#define _CRT_SECURE_NO_WARNINGS
#include "screen.h"
#include "launcher_fixture.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static launcher_screen screen;
static launcher *app;

static launcher_result send_event(launcher_event e) {
    return launcher_screen_event(&screen, e);
}

static launcher_result key(ui_key k) {
    return send_event((launcher_event){.kind = SCREEN_KEY, .key = k});
}

static void resize(uint32_t w, uint32_t h) {
    send_event((launcher_event){.kind = SCREEN_RESIZE, .width = w, .height = h});
}

static const ui_item *item(uint32_t id) {
    const ui_item *it = ui_find(&screen.ui, id, 0);
    check(it != NULL, "control exists");
    return it;
}

static bool focused(uint32_t id) {
    return screen.ui.focus >= 0 && &screen.ui.items[screen.ui.focus] == item(id);
}

static void click_at(int x, int y) {
    send_event((launcher_event){.kind = SCREEN_DOWN, .x = x, .y = y});
    send_event((launcher_event){.kind = SCREEN_UP, .x = x, .y = y});
}

static void click(uint32_t id) {
    const ui_rect r = item(id)->clip;
    check(r.width && r.height, "click target visible");
    click_at(r.x + r.width / 2, r.y + r.height / 2);
}

static void wheel(uint32_t id, int dx, int dy) {
    const ui_rect r = item(id)->clip;
    send_event((launcher_event){.kind = SCREEN_WHEEL, .x = r.x + r.width / 2,
                                .y = r.y + r.height / 2, .dx = dx, .dy = dy});
}

static int width(void *context, const char *s, size_t n) {
    (void)context;
    int px = 0;
    for (size_t i = 0; i < n; ++i) {
        if ((s[i] & 0xc0) != 0x80) {
            px += 8;
        }
    }
    return px;
}

static int height(void *context) {
    (void)context;
    return 16;
}

typedef struct recording {
    const char *expected;
    unsigned fills, runs, rows, quads;
    bool found;
    int x, y;
    ui_rect clip;
} recording;

static void clipped(ui_rect r) {
    check(r.x >= 0 && r.y >= 0 && r.width > 0 && r.height > 0 &&
          r.x + r.width <= (int)screen.ui.width && r.y + r.height <= (int)screen.ui.height,
          "positive paint clip inside viewport");
}

static void fill(void *context, ui_rect r, uint32_t color) {
    recording *p = context;
    clipped(r);
    ++p->fills;
    // Extra fills can paint the selection and caret between core quads.
    if (p->quads < screen.ui.output.count) {
        const ui_quad *q = &screen.ui.output.quads[p->quads];
        check(!(q->glyph & 255u), "core quads contain no bitmap glyphs");
        if (!memcmp(&r, &q->bounds, sizeof r) && color == q->color) {
            ++p->quads;
        }
    }
}

static void text(void *context, const char *s, size_t n, int x, int y, uint32_t color, ui_rect clip) {
    recording *p = context;
    clipped(clip);
    check(color && !memchr(s, 0, n), "text has color and an explicit length");
    ++p->runs;
    if (n == 4 && s[0] == 'Z') {
        ++p->rows;
    }
    if (p->expected && n == strlen(p->expected) && !memcmp(s, p->expected, n)) {
        p->found = true;
        p->x = x;
        p->y = y;
        p->clip = clip;
    }
}

static recording paint(const char *expected) {
    recording p = {.expected = expected};
    launcher_screen_paint(&screen, (ui_painter){&p, fill, text});
    const ui_output *out = ui_draw(&screen.ui, NULL);
    if (out) {
        check(p.quads == out->count && p.runs, "replay ui_draw fills in order with text");
    } else {
        check(!p.fills && !p.runs, "no paint at zero extent");
    }
    check(!expected || p.found, expected);
    return p;
}

static void start(void) {
    app = launcher_start(&screen);
    check(app && launcher_screen_init(&screen, app, (ui_metrics){NULL, width, height}),
          "initialize screen and controller");
    resize(840, 610);
}

static void first_run(void) {
    check(focused(SCREEN_CHOOSE), "first focus on folder picker");
    paint(NULL);
    const uint32_t focused_color = screen.ui.output.quads[item(SCREEN_CHOOSE)->first].color;
    key(UI_KEY_TAB);
    paint(NULL);
    check(!focused(SCREEN_CHOOSE) && screen.ui.output.quads[item(SCREEN_CHOOSE)->first].color != focused_color,
          "tab visibly moves focus away from picker");
    send_event((launcher_event){.kind = SCREEN_KEY, .key = UI_KEY_TAB, .shift = true});
    check(focused(SCREEN_CHOOSE), "reverse traversal");
    send_event((launcher_event){.kind = SCREEN_KEY, .key = UI_KEY_ENTER, .repeat = true});
    const ui_rect r = item(SCREEN_CHOOSE)->clip;
    click_at(r.x + r.width, r.y + r.height / 2);
    check(!picks, "exclusive edge and repeated enter do not open picker");
    send_event((launcher_event){.kind = SCREEN_DOWN, .x = r.x, .y = r.y});
    send_event((launcher_event){.kind = SCREEN_BLUR});
    send_event((launcher_event){.kind = SCREEN_UP, .x = r.x, .y = r.y});
    check(screen.ui.capture < 0 && !picks, "focus loss cancels capture");
    click(SCREEN_CHOOSE);
    check(!picks, "ignore clicks until the window regains focus");
    send_event((launcher_event){.kind = SCREEN_FOCUS});
    resize(0, 0);
    paint(NULL);
    click_at(r.x + r.width / 2, r.y + r.height / 2);
    check(!picks, "no hits when minimized");
    resize(840, 610);
    strcpy(chosen, root);
    click(SCREEN_CHOOSE);
    check(picks == 1 && !strcmp(launcher_read(app)->root, root), "center activates CHOOSE once");
    click(SCREEN_OPEN);
    check(!focused(SCREEN_OPEN) && !commands && !prompts, "open disabled without selection");
    for (size_t i = 0; i < screen.ui.count; ++i) {
        key(UI_KEY_TAB);
        check(!focused(SCREEN_OPEN) && !focused(SCREEN_CREATE) && !focused(SCREEN_TRASH) &&
              !focused(SCREEN_RETRY), "tab skips disabled controls");
    }
}

static void type(const char *s) {
    check(send_event((launcher_event){.kind = SCREEN_TEXT, .text = s, .length = strlen(s)}).redraw,
          "editing requests repaint");
}

static void select_all(void) {
    send_event((launcher_event){.kind = SCREEN_KEY, .key = UI_KEY_A, .ctrl = true});
}

static void names(void) {
    click(SCREEN_NAME);
    check(launcher_screen_accepts_text(&screen), "focused name accepts clipboard text");
    type("Meu Jogo");
    paint(game);
    key(UI_KEY_ENTER);
    check(!strcmp(launcher_read(app)->path, game), "create the previewed path by enter");
    click(SCREEN_NAME);
    select_all();
    type("../outside");
    click(SCREEN_CREATE);
    check(!item(SCREEN_CREATE)->node.action && !focused(SCREEN_CREATE) && launcher_read(app)->count == 1,
          "invalid name disables create");
    type("!");
    check(!strcmp(screen.name, "../outside!") && focused(SCREEN_NAME),
          "clicking disabled create leaves the name ready for typing");
    select_all();
    char full[PATH_BYTES];
    memset(full, 'x', sizeof full - 1);
    full[sizeof full - 1] = 0;
    type(full);
    send_event((launcher_event){.kind = SCREEN_TEXT, .text = "a", .length = 1});
    check(!strcmp(screen.name, full) && screen.edit.caret == PATH_BYTES - 1 && screen.edit.scroll,
          "one byte over capacity leaves the name and caret intact");
    const recording scrolled = paint(full);
    check(scrolled.x + width(NULL, full, strlen(full)) == scrolled.clip.x + scrolled.clip.width - 1,
          "entire last scalar and caret fit the name viewport");
    const uint32_t generation = screen.ui.output.generation;
    check(key(UI_KEY_HOME).redraw && !screen.edit.scroll && paint(full).x == scrolled.clip.x &&
          screen.ui.output.generation == generation, "text scroll repaints without new quads");
    select_all();
    type("Ação🙂");
    key(UI_KEY_LEFT);
    check(screen.edit.caret == strlen("Ação"), "left crosses a four-byte scalar");
    key(UI_KEY_DELETE);
    key(UI_KEY_HOME);
    key(UI_KEY_RIGHT);
    send_event((launcher_event){.kind = SCREEN_KEY, .key = UI_KEY_RIGHT, .shift = true});
    check(screen.edit.caret == 3 && screen.edit.anchor == 1, "select one scalar");
    const char *bad[] = {"a\0b", "\xc3", "\xc0\xaf", "\xed\xa0\x80", "\xf4\x90\x80\x80",
                         "a\nb", "a\rb", "\xc2\x85", "\xe2\x80\xa8", "\xe2\x80\xa9"};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        send_event((launcher_event){.kind = SCREEN_TEXT, .text = bad[i],
                                    .length = i == 0 ? 3 : strlen(bad[i])});
        check(!strcmp(screen.name, "Ação") && screen.edit.caret == 3 && screen.edit.anchor == 1,
              "invalid commit preserves text and selection");
    }
    key(UI_KEY_BACKSPACE);
    check(!strcmp(screen.name, "Aão"), "backspace removes selected scalar");
    type("ç");
    key(UI_KEY_END);
    recording name = paint("Ação");
    click_at(name.x + 8, name.y + 8);
    check(screen.edit.caret == 1, "click uses drawing metrics");
    char dest[PATH_BYTES];
    path(dest, root, "Ação");
    send_event((launcher_event){.kind = SCREEN_BLUR});
    check(!launcher_screen_accepts_text(&screen), "blur cancels clipboard input");
    resize(0, 0);
    resize(460, 560);
    send_event((launcher_event){.kind = SCREEN_FOCUS});
    check(focused(SCREEN_NAME) && screen.edit.caret == 1, "restore name focus after minimize");
    const recording preview = paint(dest);
    wheel(SCREEN_DESTINATION, 0, 1000);
    const recording end = paint(dest);
    check(end.x < preview.x && end.x + width(NULL, dest, strlen(dest)) == end.clip.x + end.clip.width,
          "read the entire destination in a narrow window");
    resize(840, 610);
    click(SCREEN_CREATE);
    check(!strcmp(launcher_read(app)->path, dest) && !commands, "UTF-8 project matches its preview");
}

static void modal_events(void *owner) {
    check(owner == &screen, "dialog owner");
    const size_t before = launcher_read(app)->selected;
    const ui_rect r = item(SCREEN_LIST)->clip;
    send_event((launcher_event){.kind = SCREEN_BLUR});
    send_event((launcher_event){.kind = SCREEN_FOCUS});
    click_at(r.x + 5, r.y + (before ? 0 : screen.row_height) + 5);
    send_event((launcher_event){.kind = SCREEN_TIMER});
    const launcher_result close = send_event((launcher_event){.kind = SCREEN_CLOSE});
    check(!close.quit && !close.hide && !polls && launcher_read(app)->selected == before,
          "no reentrant selection, poll or close");
}

static void dialogs(void) {
    in_dialog = modal_events;
    pick_result = DESKTOP_CANCEL;
    strcpy(chosen, other);
    click(SCREEN_CHOOSE);
    check(picks == 2 && !strcmp(launcher_read(app)->root, root) && launcher_read(app)->selected == 0,
          "cancel preserves root and selection");
    pick_result = DESKTOP_OK;
    check(files_write(other, "CMakeLists.txt", "external"), "prepare untrusted source");
    click(SCREEN_EXISTING);
    check(prompts == 1 && !commands && !strcmp(launcher_read(app)->root, root), "decline trust");

    const recording row = paint("Meu Jogo");
    click_at(row.x + 4, row.y + 4);
    check(!strcmp(launcher_read(app)->path, game) && !commands, "select by visible name");
    click(SCREEN_TRASH);
    check(prompts == 2 && !moves && !strcmp(launcher_read(app)->path, game), "cancel delete");
    confirm = true;
    replace = true;
    click(SCREEN_TRASH);
    check(prompts == 3 && !moves && launcher_read(app)->selected == SIZE_MAX, "refuse replacement");
    char replacement[PATH_BYTES];
    path(replacement, work, "replacement");
    move(game, replacement);
    move(moved, game);
    replace = false;
    send_event((launcher_event){.kind = SCREEN_FOCUS});
    click_at(row.x + 4, row.y + 4);
    click(SCREEN_TRASH);
    check(prompts == 4 && moves == 1 && !*launcher_read(app)->path, "trash unchanged project once");
    move(moved, game);
    in_dialog = NULL;
    confirm = false;
}

static void project(const char *name) {
    char dir[PATH_BYTES];
    path(dir, root, name);
    check(files_ensure(dir) && files_write(dir, "CMakeLists.txt", "fixture") &&
          files_write(dir, "olivia.project", "1\n"), "add marked project");
}

static void projects(void) {
    check(send_event((launcher_event){.kind = SCREEN_CLOSE}).quit, "idle quit");
    launcher_stop(app);
    for (int i = 0; i < 148; ++i) {
        char name[8];
        snprintf(name, sizeof name, "Z%03d", i);
        project(name);
    }
    start();
    check(focused(SCREEN_LIST) && launcher_read(app)->count == 150, "restore root and focus list");
    check(!launcher_screen_accepts_text(&screen), "list never requests clipboard text");
    key(UI_KEY_ENTER);
    check(!commands && prompts == 4, "no selection ignores enter");
    wheel(SCREEN_LIST, 0, 130);
    const recording row = paint("Z128");
    const ui_rect list = item(SCREEN_LIST)->clip;
    check(row.rows == (unsigned)((list.height + screen.row_height - 1) / screen.row_height) &&
          screen.list.first == 130, "only visible rows beyond the node limit");
    click_at(row.x + 4, row.y + 4);
    check(launcher_read(app)->selected == 130, "pointer selects absolute index");
    key(UI_KEY_UP);
    check(launcher_read(app)->selected == 129 && screen.list.first == 129, "reveal prior row");
    key(UI_KEY_PAGE_DOWN);
    check(launcher_read(app)->selected > 129 && screen.list.first > 129, "page navigation");

    char selected[PATH_BYTES];
    strcpy(selected, launcher_read(app)->path);
    const size_t index = launcher_read(app)->selected;
    const int x = list.x + 5, y = list.y + 5;
    send_event((launcher_event){.kind = SCREEN_DOWN, .x = x, .y = y});
    check(screen.ui.capture >= 0, "list captures down");
    project("AAA");
    send_event((launcher_event){.kind = SCREEN_FOCUS});
    send_event((launcher_event){.kind = SCREEN_UP, .x = x, .y = y});
    check(!strcmp(launcher_read(app)->path, selected) && launcher_read(app)->selected == index + 1,
          "refresh reorders by identity and discards stale hit");
    send_event((launcher_event){.kind = SCREEN_DOWN, .x = x, .y = y});
    resize(460, 560);
    send_event((launcher_event){.kind = SCREEN_UP, .x = x, .y = y});
    check(!strcmp(launcher_read(app)->path, selected) && !commands, "resize discards stale hit");
    const recording begin = paint(selected);
    click(SCREEN_SELECTION);
    key(UI_KEY_END);
    const recording end = paint(selected);
    check(strlen(selected) > UI_LABEL_BYTES && end.x < begin.x &&
          end.x + width(NULL, selected, strlen(selected)) <= end.clip.x + end.clip.width,
          "last character reachable in long selection");
    wheel(SCREEN_SELECTION, -1000, 0);
    check(paint(selected).x == begin.x, "wheel returns to path start");
    resize(840, 610);
    strcpy(chosen, selected);
    click(SCREEN_OPEN);
    check(prompts == 5 && !commands, "open requests trust for the selected project");
    wheel(SCREEN_LIST, 0, -1000);
    const recording game_row = paint("Meu Jogo");
    click_at(game_row.x + 4, game_row.y + 4);
    check(!strcmp(launcher_read(app)->path, game) && !commands, "select a managed project");
}

static launcher_result tick(void) {
    return send_event((launcher_event){.kind = SCREEN_TIMER});
}

static void diagnostics(void) {
    // Fill exactly 32 KiB so the controller drops only the first byte of ç.
    char chunk[OUTPUT_BYTES];
    memset(chunk, 'x', sizeof chunk);
    memcpy(chunk, "ç\n", 3);
    chunk[OUTPUT_BYTES - 3] = '\n';
    chunk[OUTPUT_BYTES - 2] = 0;
    running_output = chunk;
    tick();
    for (size_t i = 0; i < OUTPUT_BYTES - 2; i += 2) {
        chunk[i] = 'y';
        chunk[i + 1] = '\n';
    }
    running_output = chunk;
    tick();
    running_output = "tail";
    tick();
    check((unsigned char)launcher_read(app)->log[0] == 0xa7 && screen.log.first > 0,
          "trim split UTF-8 and follow output");
    paint("tail");
    click(SCREEN_LOG);
    key(UI_KEY_PAGE_UP);
    check(screen.log.first < screen.log.last, "page up while busy");
    wheel(SCREEN_LOG, 0, -10000);
    paint("\xef\xbf\xbd");
    check(!screen.log.first && (unsigned char)launcher_read(app)->log[0] == 0xa7,
          "replace invalid bytes only for display");
    key(UI_KEY_END);
    check(screen.log.x > 0, "horizontal log scroll");
    running_output = "\nnew\n";
    tick();
    check(!screen.log.first, "reading earlier output suppresses following");
    key(UI_KEY_HOME);
    send_event((launcher_event){.kind = SCREEN_KEY, .key = UI_KEY_END, .ctrl = true});
    paint("new");
}

static void jobs(void) {
    fail_step = 2;
    key(UI_KEY_ENTER);
    check(launcher_read(app)->busy && commands == 1 && !strcmp(source, game), "configure selection");
    check(!launcher_screen_accepts_text(&screen), "no deferred clipboard input during a job");
    click(SCREEN_OPEN);
    click(SCREEN_LIST);
    click(SCREEN_NAME);
    send_event((launcher_event){.kind = SCREEN_TEXT, .text = "x", .length = 1});
    check(!*screen.name && commands == 1 && !strcmp(launcher_read(app)->path, game),
          "busy blocks duplicate jobs, edits and selection");
    tick();
    paint("Building Olivia Editor and the game module…");
    tick();
    check(launcher_read(app)->retry && !editors && commands == 2, "build failure enables retry");
    paint("injected failure");
    paint("Build failed. Fix the errors and retry.");
    fail_step = 0;
    click(SCREEN_RETRY);
    check(commands == 3 && !strcmp(source, game) && !*launcher_read(app)->log,
          "retry configures original source with a fresh log");
    diagnostics();
    const launcher_result close = send_event((launcher_event){.kind = SCREEN_CLOSE});
    check(close.hide && !close.quit, "hide while busy");
    const unsigned before = polls;
    running_output = "";
    check(!tick().quit && polls == before + 1 && commands == 3, "empty poll keeps hidden owner alive");
    check(!tick().quit && !tick().quit && !tick().quit && editors == 1, "poll through editor startup");
    check(tick().quit && !launcher_read(app)->busy && commands == 5, "quit only after editor exit");
    launcher_stop(app);
}

int main(void) {
    scratch();
    path(root, work, "Projects with a path longer than the UI label capacity");
    path(game, root, "Meu Jogo");
    check(files_ensure(root), "prepare long root");
    start();
    first_run();
    names();
    dialogs();
    projects();
    jobs();
    return EXIT_SUCCESS;
}
