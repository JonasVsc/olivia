#define _GNU_SOURCE
#define _CRT_SECURE_NO_WARNINGS
#include "launcher_fixture.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

// Real, isolated directories. Substitute only the external interactions.
char work[PATH_BYTES], root[PATH_BYTES], other[PATH_BYTES], game[PATH_BYTES];
char moved[PATH_BYTES], chosen[PATH_BYTES], build[PATH_BYTES], source[PATH_BYTES];
desktop_result pick_result = DESKTOP_OK, trash_result = DESKTOP_OK;
bool confirm, available = true, replace, replace_root, reached = true;
unsigned prompts, moves, commands, editors, picks, polls;
int fail_step;
void (*in_dialog)(void *owner);
const char *running_output;

void check(bool ok, const char *name) {
    if (!ok) {
        fprintf(stderr, "%s: expected true, got false\n", name);
        exit(EXIT_FAILURE);
    }
}

void path(char *result, const char *dir, const char *name) {
    check(files_join(result, dir, name), "fixture path fits");
}

void scratch(void) {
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

void move(const char *from, const char *to) {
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
    ++picks;
    if (in_dialog) {
        in_dialog(owner);
    }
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
    (void)title;
    ++prompts;
    if (in_dialog) {
        in_dialog(owner);
    }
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
    ++polls;
    if (running_output) {
        check(strlen(running_output) < OUTPUT_BYTES, "poll output fits");
        strcpy(output, running_output);
        running_output = NULL;
        return RUNNING;
    }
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
