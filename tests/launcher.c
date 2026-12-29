#define _GNU_SOURCE
#define _CRT_SECURE_NO_WARNINGS
#include "launcher.h"
#include "files.h"
#include "process.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

// Real, isolated directories. Substitute only the external interactions.
static char work[PATH_BYTES], root[PATH_BYTES], other[PATH_BYTES], game[PATH_BYTES];
static char moved[PATH_BYTES], chosen[PATH_BYTES], build[PATH_BYTES], source[PATH_BYTES];
static desktop_result pick_result = DESKTOP_OK, trash_result = DESKTOP_OK;
static bool confirm, available = true, replace, replace_root, reached = true;
static unsigned prompts, moves, commands, editors;
static int fail_step;

static void check(bool ok, const char *name) {
    if (!ok) {
        fprintf(stderr, "%s: expected true, got false\n", name);
        exit(EXIT_FAILURE);
    }
}

static void path(char *result, const char *dir, const char *name) {
    check(files_join(result, dir, name), "fixture path fits");
}

static void scratch(void) {
#ifdef _WIN32
    wchar_t dir[PATH_BYTES];
    DWORD count = GetCurrentDirectoryW(PATH_BYTES, dir);
    check(count && count < PATH_BYTES - 40, "read test directory");
    swprintf(dir + count, PATH_BYTES - count, L"\\test-%lu-%llu", GetCurrentProcessId(), GetTickCount64());
    check(CreateDirectoryW(dir, NULL) && !_wputenv_s(L"LOCALAPPDATA", dir) &&
          WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, dir, -1, work, PATH_BYTES, NULL, NULL),
          "isolate settings and builds");
#else
    char name[] = "test-XXXXXX";
    char cwd[PATH_BYTES];
    check(getcwd(cwd, sizeof cwd) && mkdtemp(name), "create scratch directory");
    path(work, cwd, name);
    check(!setenv("XDG_CONFIG_HOME", work, 1) && !setenv("XDG_CACHE_HOME", work, 1),
          "isolate settings and builds");
#endif
    path(root, work, "Games");
    path(other, work, "Other");
    path(game, root, "Meu Jogo");
    path(moved, work, "Trash");
    check(files_ensure(root) && files_ensure(other), "prepare two roots");
}

static void move(const char *from, const char *to) {
#ifdef _WIN32
    wchar_t a[PATH_BYTES], b[PATH_BYTES];
    check(MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, from, -1, a, PATH_BYTES) &&
          MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, to, -1, b, PATH_BYTES) &&
          MoveFileW(a, b), "move fixture without replacement");
#else
    check(!rename(from, to), "move fixture");
#endif
}

desktop_result native_pick(void *owner, const char *title, char *result, char *error) {
    (void)owner;
    check(title && *title, "picker title");
    strcpy(result, chosen);
    strcpy(error, "picker failed");
    return pick_result;
}

bool native_can_trash(const char *project) {
    check(project && *project, "trash probe has path");
    return available;
}

desktop_result native_trash(void *owner, const char *project, char *error) {
    (void)owner;
    check(!strcmp(project, game), "only selected child sent to trash");
    ++moves;
    if (trash_result == DESKTOP_OK) {
        move(project, moved);
    }
    strcpy(error, "trash refused");
    return trash_result;
}

bool ui_confirm(void *owner, const char *title, const char *message, bool danger) {
    (void)owner;
    (void)title;
    ++prompts;
    if (danger) {
        check(strstr(message, game) && strstr(message, "all its contents"), "destructive prompt");
        if (replace) {
            move(game, moved);
            check(files_ensure(game) && files_write(game, "CMakeLists.txt", "replacement"),
                  "replace during confirmation");
        } else if (replace_root) {
            move(root, moved);
            check(files_ensure(root), "replace root");
            char prior[PATH_BYTES];
            path(prior, moved, "Meu Jogo");
            move(prior, game);
        }
    } else {
        check(strstr(message, chosen) && strstr(message, "native code"), "trust prompt");
    }
    return confirm;
}

bool process_start(process *job, const char *const *args) {
    ++commands;
    if (!strcmp(args[1], "-S")) {
        check(!strcmp(args[3], "-B") && !strcmp(args[5], "-G"), "configure operands");
        strcpy(source, args[2]);
        strcpy(build, args[4]);
        bool checkout = false, editor = false;
        for (size_t i = 6; args[i]; ++i) {
            checkout |= !strncmp(args[i], "-DOLIVIA_ROOT=", 14);
            editor |= !strcmp(args[i], "-DOLIVIA_BUILD_EDITOR=ON");
        }
        check(checkout && editor && !strncmp(build, work, strlen(work)), "checkout and private build");
        job->child = 1;
    } else if (!strcmp(args[1], "--build")) {
        check(!strcmp(args[2], build) && !strcmp(args[3], "--config") && *args[4] &&
              !strcmp(args[5], "--target") && !strcmp(args[6], "olivia_editor") &&
              !strcmp(args[7], "olivia_module"), "build both targets for this configuration");
        char manifest[128], executable[PATH_BYTES];
        snprintf(manifest, sizeof manifest, "editor-%s.txt", args[4]);
        path(executable, build, "custom editor");
        check(files_write(build, manifest, executable), "publish editor path");
        job->child = 2;
    } else {
        check(strstr(args[0], "custom editor") && !strcmp(args[1], build) && !args[2],
              "resolved editor gets build root only");
        ++editors;
        job->child = 3;
    }
    job->output = 0;
    return true;
}

process_result process_poll(process *job, char *output) {
    if (job->child == fail_step) {
        strcpy(output, "injected failure\n");
        return FAILED_EXIT;
    }
    if (job->child == 3 && reached) {
        if (!job->output++) {
            strcpy(output, "Opened ");
            return RUNNING;
        }
        strcpy(output, "Edit x=0\n");
    } else {
        strcpy(output, "A folder named Opened Edit x=0\n");
    }
    return SUCCEEDED_EXIT;
}

static void finish(launcher *app) {
    for (int i = 0; i < 8 && launcher_read(app)->busy; ++i) {
        launcher_tick(app);
    }
    check(!launcher_read(app)->busy, "bounded process sequence");
}

static void choose(launcher *app, const char *dir, action command) {
    strcpy(chosen, dir);
    launcher_action(app, command, NULL);
}

static void creation(launcher *app) {
    const launcher_view *view = launcher_read(app);
    check(!*view->root && !view->count && !view->can_delete, "first use");
    choose(app, root, CHOOSE);
    check(!strcmp(view->root, root) && !view->count, "empty root");
    char dest[PATH_BYTES];
    const char *invalid[] = {"", ".", "..", "abc.", "../outside", "a\\b", "a/b", "C:Game",
        "nUL.txt", "COM1", "COM²", "lpt4.c", "PRN", "game ", "a\nb", "x;y", ".olivia-new-123",
        "trailing[", "trailing]", "]["};
    for (size_t i = 0; i < sizeof invalid / sizeof *invalid; ++i) {
        check(!launcher_destination(app, invalid[i], dest), invalid[i]);
    }
    char huge[PATH_BYTES];
    memset(huge, 'a', sizeof huge - 1);
    huge[sizeof huge - 1] = 0;
    check(!launcher_destination(app, huge, dest), "overlong path");
    check(launcher_destination(app, "[demo]", dest), "balanced CMake brackets");
    path(dest, work, "invalid[" SEP "game");
    check(!files_supported(dest, 0), "unbalanced bracket in parent");
    folder base, project;
    path(dest, root, "partial");
    check(files_folder(&base, root) && files_write(other, "CMakeLists.txt", "test") &&
          !files_create(&base, other, dest, &project) && !files_folder(&project, dest),
          "interrupted copy leaves no destination");

    launcher_action(app, CREATE, "Meu Jogo");
    check(!strcmp(view->path, game) && view->can_delete && view->count == 1, "created and selected");
    check(files_write(game, "game.c", "independent edit"), "edit one");
    launcher_action(app, CREATE, "Meu Jogo");
    char text[PATH_BYTES];
    check(files_read(game, "game.c", text) && !strcmp(text, "independent edit"), "duplicate safe");
    launcher_action(app, CREATE, "Ação");
    check(view->count == 2 && !strcmp(launcher_name(app, view->selected), "Ação") &&
          files_read(view->path, "game.c", text) && strcmp(text, "independent edit"),
          "accented independent copy");
    pick_result = DESKTOP_CANCEL;
    choose(app, other, CHOOSE);
    check(!strcmp(view->root, root) && view->selected == 0, "cancel keeps selection");
    pick_result = DESKTOP_ERROR;
    choose(app, other, CHOOSE);
    check(!strcmp(view->status, "picker failed") && view->selected == 0, "picker failure");
    pick_result = DESKTOP_OK;
    choose(app, other, CHOOSE);
    check(!view->count && view->selected == SIZE_MAX && !view->can_delete, "new root clears selection");
    choose(app, root, CHOOSE);
    check(view->count == 2 && commands == 0 && !prompts, "listing executes nothing");
}

static void opening(launcher *app) {
    const launcher_view *v = launcher_read(app);
    check(!strcmp(v->root, root) && v->count == 2, "restart");
    launcher_select(app, 0);
    launcher_select(app, 1);
    check(!strcmp(v->path, game) && !commands, "select second without building");
    fail_step = 2;
    launcher_action(app, OPEN, NULL);
    check(v->busy && !strcmp(source, game), "only selected project configured");
    check(strlen(build) <= strlen(work) + 48, "compact build path leaves room for generated files");
    char previous[PATH_BYTES];
    strcpy(previous, build);
    launcher *second = launcher_start(NULL);
    check(second != NULL, "second instance");
    launcher_select(second, 1);
    launcher_action(second, TRASH, NULL);
    launcher_action(second, OPEN, NULL);
    check(commands == 1 && moves == 0 && !prompts && !launcher_read(second)->busy, "build lock");
    finish(app);
    check(v->retry && strstr(v->log, "injected failure") && !editors, "no stale launch");
    fail_step = 0;
    launcher_action(app, RETRY, NULL);
    launcher_tick(app);
    launcher_tick(app);
    launcher_action(second, TRASH, NULL);
    check(v->busy && editors == 1 && !prompts && !strcmp(previous, build), "editor lock and reuse");
    finish(app);
    launcher_stop(second);
    check(files_write(build, "olivia-source", other), "simulate incompatible cache");
    unsigned calls = commands;
    launcher_action(app, OPEN, NULL);
    check(!v->busy && v->retry && commands == calls, "refuse mismatched cache before CMake");
    check(files_write(build, "olivia-source", game), "restore cache origin");

    char old[PATH_BYTES], path_bad[PATH_BYTES];
    path(old, other, "Viewer");
    path(path_bad, other, "build");
    check(files_ensure(old) && files_write(old, "CMakeLists.txt", "old") &&
          files_ensure(path_bad) && files_write(path_bad, "CMakeLists.txt", "bad") &&
          files_write(path_bad, "CMakeCache.txt", "cache") && files_write(path_bad, "olivia.project", "1\n"),
          "old project and build tree");
    unsigned before = commands;
    choose(app, path_bad, EXISTING);
    check(commands == before && !prompts, "reject build tree");
    choose(app, old, EXISTING);
    check(prompts == 1 && commands == before, "declined trust");
    confirm = true;
    reached = false;
    choose(app, old, EXISTING);
    finish(app);
    check(v->retry && !strcmp(v->root, root), "exit before Edit does not establish trust");
    reached = true;
    launcher_action(app, RETRY, NULL);
    finish(app);
    check(prompts == 3 && !v->retry && !strcmp(v->root, root), "retry with trust");
    choose(app, other, CHOOSE);
    check(v->count == 1 && !strcmp(launcher_name(app, 0), "Viewer") &&
          !files_read(old, "olivia.project", previous), "unmarked viewer listed unchanged");
    strcpy(previous, build);
    move(old, moved);
    check(files_ensure(old) && files_write(old, "CMakeLists.txt", "new") &&
          files_write(old, "olivia.project", "2\n"), "replacement project");
    launcher_action(app, REFRESH, NULL);
    check(!v->count, "unknown format and replaced identity");
    check(files_write(old, "olivia.project", "1\n"), "marker only");
    launcher_action(app, REFRESH, NULL);
    launcher_select(app, 0);
    check(!v->can_delete, "marker grants no delete permission");
    launcher_action(app, TRASH, NULL);
    check(!moves && prompts == 3, "unmanaged project cannot reach confirmation");
    launcher_action(app, OPEN, NULL);
    finish(app);
    check(prompts == 4 && strcmp(previous, build), "marker grants no trust or cache reuse");
    path(old, other, "prior");
    move(moved, old);
    choose(app, root, CHOOSE);
}

static void removal(launcher *app) {
    const launcher_view *v = launcher_read(app);
    launcher_select(app, 1);
    confirm = false;
    launcher_action(app, TRASH, NULL);
    check(!moves && !strcmp(v->path, game), "cancel keeps project");
    confirm = true;
    available = false;
    launcher_action(app, TRASH, NULL);
    check(!moves && !v->can_delete, "unavailable trash");
    available = true;
    launcher_action(app, REFRESH, NULL);
    trash_result = DESKTOP_ERROR;
    launcher_action(app, TRASH, NULL);
    check(moves == 1 && !strcmp(v->path, game) && !strcmp(v->status, "trash refused"), "trash failure");
    trash_result = DESKTOP_OK;
    launcher_action(app, TRASH, NULL);
    check(moves == 2 && v->count == 1 && !*v->path && !strcmp(launcher_name(app, 0), "Ação"), "trash one");
    move(moved, game);
    launcher_action(app, REFRESH, NULL);
    char text[PATH_BYTES];
    check(v->count == 2 && files_read(game, "game.c", text) && !strcmp(text, "independent edit"),
          "restored edits");
    launcher_select(app, 1);
    replace = true;
    launcher_action(app, TRASH, NULL);
    check(moves == 2 && v->count == 1 && !*v->path, "refuse swapped project");
    path(text, other, "replacement");
    move(game, text);
    move(moved, game);
    launcher_action(app, REFRESH, NULL);
    launcher_select(app, 1);
    replace = false;
    replace_root = true;
    launcher_action(app, TRASH, NULL);
    check(moves == 2 && !*v->root && files_source(game), "refuse replaced root with original child");
}

int main(void) {
    scratch();
    launcher *app = launcher_start(NULL);
    check(app != NULL, "start");
    creation(app);
    launcher_stop(app);
    app = launcher_start(NULL);
    check(app != NULL, "restart");
    opening(app);
    removal(app);
    launcher_stop(app);
    return EXIT_SUCCESS;
}
