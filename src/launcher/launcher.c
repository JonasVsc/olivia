#define _CRT_SECURE_NO_WARNINGS
#include "launcher.h"

#include "files.h"
#include "process.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum { CONFIGURE, COMPILE, EDIT } stage;

struct launcher {
    void *owner;
    launcher_view view;
    folder root, *projects;
    size_t capacity;
    char settings[PATH_BYTES], cache[PATH_BYTES], error[ERROR_BYTES];

    // A job owns its source snapshot independently of the visible selection.
    folder source;
    char build[PATH_BYTES], log[LAUNCHER_LOG_BYTES];
    stage step;
    process job;
    intptr_t lock;
    size_t prefix;
    bool opened, saved;
};

const launcher_view *launcher_read(const launcher *app) {
    return &app->view;
}

static const char *basename_of(const char *path) {
    const char *slash = strrchr(path, SEP[0]);
    return slash ? slash + 1 : path;
}

const char *launcher_name(const launcher *app, size_t index) {
    return index < app->view.count ? basename_of(app->projects[index].path) : "";
}

static bool known(const launcher *app, const folder *project) {
    char saved[PATH_BYTES];
    return files_read(app->settings, project->id, saved) && !strcmp(project->path, saved);
}

static bool remember(const launcher *app, const folder *project) {
    return files_write(app->settings, project->id, project->path);
}

static bool matches(const folder *a, const folder *b) {
    return !strcmp(a->id, b->id) && !strcmp(a->path, b->path);
}

static bool direct(const launcher *app, const folder *project) {
    char path[PATH_BYTES];
    const char *name = basename_of(project->path);
    return *name && files_join(path, app->root.path, name) && !strcmp(path, project->path) &&
           strcmp(project->id, app->root.id) && files_same(&app->root) && files_same(project) &&
           files_source(path);
}

static bool managed(const launcher *app, const folder *project) {
    return known(app, project) && native_can_trash(project->path) && direct(app, project);
}

static void select_row(launcher *app, size_t index) {
    launcher_view *v = &app->view;
    v->selected = index < v->count ? index : SIZE_MAX;
    v->path = index < v->count ? app->projects[index].path : "";
    v->can_delete = index < v->count && managed(app, &app->projects[index]);
}

void launcher_select(launcher *app, size_t index) {
    if (!app->view.busy) {
        select_row(app, index);
        app->view.retry = false;
        app->view.status = !*app->view.path ? "Select a project." : app->view.can_delete ?
            "Ready to open." : "Open a trusted project to manage it. Deletion requires system trash support.";
    }
}

static bool collect(void *context, const char *name) {
    launcher *app = context;
    folder entry;
    char path[PATH_BYTES], marker[PATH_BYTES];
    if (!strcmp(name, ".") || !strcmp(name, "..") || !strncmp(name, ".olivia-new-", 12) ||
        !files_join(path, app->root.path, name) || !files_folder(&entry, path) ||
        !files_source(path) || !strcmp(entry.id, app->root.id) ||
        !((files_read(path, "olivia.project", marker) && !strcmp(marker, "1\n")) ||
          known(app, &entry))) {
        return true;
    }
    for (size_t i = 0; i < app->view.count; ++i) {
        if (!strcmp(app->projects[i].id, entry.id)) {
            return true;
        }
    }
    if (app->view.count == app->capacity) {
        if (app->capacity > SIZE_MAX / sizeof entry / 2) {
            return false;
        }
        size_t next = app->capacity ? app->capacity * 2 : 8;
        folder *items = realloc(app->projects, next * sizeof entry);
        if (!items) {
            return false;
        }
        app->projects = items;
        app->capacity = next;
    }
    app->projects[app->view.count++] = entry;
    return true;
}

static int compare(const void *a, const void *b) {
    return strcmp(((const folder *)a)->path, ((const folder *)b)->path);
}

static bool refresh(launcher *app, const folder *prefer) {
    folder previous = {0};
    if (prefer) {
        previous = *prefer;
    } else if (app->view.selected < app->view.count) {
        previous = app->projects[app->view.selected];
    }
    app->view.count = 0;
    select_row(app, SIZE_MAX);
    if (!app->root.path[0]) {
        return true;
    }
    if (!files_same(&app->root) || !files_list(&app->root, collect, app) || !files_same(&app->root)) {
        app->view.count = 0;
        app->root.path[0] = 0;
        app->view.status = "Projects folder missing, changed or unreadable. Choose a projects folder.";
        return false;
    }
    if (app->view.count > 1) {
        qsort(app->projects, app->view.count, sizeof *app->projects, compare);
    }
    for (size_t i = 0; i < app->view.count; ++i) {
        if (matches(&previous, &app->projects[i])) {
            select_row(app, i);
            break;
        }
    }
    return true;
}

launcher *launcher_start(void *owner) {
    launcher *app = calloc(1, sizeof *app);
    if (!app || !files_storage(app->settings, app->cache)) {
        free(app);
        return NULL;
    }
    app->owner = owner;
    app->view = (launcher_view){
        .root = app->root.path, .path = "", .log = app->log, .selected = SIZE_MAX,
        .status = "Choose a projects folder or open an existing game."
    };
    char path[PATH_BYTES];
    if (files_read(app->settings, "root", path)) {
        if (!files_folder(&app->root, path)) {
            app->view.status = "Saved folder unavailable. Choose a projects folder.";
        } else if (refresh(app, NULL)) {
            app->view.status = "Select a project or create a new one.";
        }
    }
    return app;
}

void launcher_stop(launcher *app) {
    free(app->projects);
    free(app);
}

static bool valid_name(const char *name) {
    if (!name || !*name || !strncmp(name, ".olivia-new-", 12) ||
        strpbrk(name, "/\\:*?\"<>|;") || strchr(" .", name[strlen(name)-1])) {
        return false;
    }
    for (const char *p = name; *p; ++p) {
        if ((unsigned char)*p < 32) {
            return false;
        }
    }
    char stem[16] = {0};
    size_t n = strcspn(name, ".");
    while (n && name[n-1] == ' ') {
        --n;
    }
    if (n >= sizeof stem) {
        return true;
    }
    for (size_t i = 0; i < n; ++i) {
        stem[i] = (char)toupper((unsigned char)name[i]);
    }
    if (!strncmp(stem, "COM", 3) || !strncmp(stem, "LPT", 3)) {
        return !((n == 4 && strchr("123456789", stem[3])) || !strcmp(stem + 3, "¹") ||
                 !strcmp(stem + 3, "²") || !strcmp(stem + 3, "³"));
    }
    return strcmp(stem, "CON") && strcmp(stem, "AUX") && strcmp(stem, "NUL") &&
           strcmp(stem, "PRN") && strcmp(stem, "CONIN$") && strcmp(stem, "CONOUT$");
}

bool launcher_destination(const launcher *app, const char *name, char *path) {
    return app->root.path[0] && valid_name(name) && files_join(path, app->root.path, name) &&
           files_supported(path, 32);
}

static void create(launcher *app, const char *name) {
    char path[PATH_BYTES];
    folder project;
    if (!launcher_destination(app, name, path)) {
        app->view.status = "Use a shorter, valid single folder name.";
    } else if (!files_create(&app->root, OLIVIA_CHECKOUT "/examples/minimal_game", path, &project)) {
        app->view.status = "Cannot create project. Check the destination, permissions and template.";
    } else {
        bool saved = remember(app, &project);
        if (refresh(app, &project)) {
            app->view.status = saved ? "Project created. Choose Open to start Olivia Editor." :
                                       "Project created. Could not save its identity.";
        }
    }
}

static void trash(launcher *app) {
    folder project = app->projects[app->view.selected];
    intptr_t lock = files_lock(app->settings, &project);
    if (!lock) {
        app->view.status = "Project in use or lock unavailable. Close its editor and try again.";
        return;
    }
    char prompt[2 * PATH_BYTES + 160];
    snprintf(prompt, sizeof prompt, "Move “%s” and all its contents to the system trash?\n\n%s",
             basename_of(project.path), project.path);
    const char *status = "Project changed or trash unavailable. Move refused.";
    if (managed(app, &project)) {
        if (!ui_confirm(app->owner, "Delete project?", prompt, true)) {
            status = "Move canceled.";
        } else if (managed(app, &project)) {
            desktop_result result = native_trash(app->owner, project.path, app->error);
            if (result == DESKTOP_OK && !files_same(&project)) {
                select_row(app, SIZE_MAX);
                status = "Project moved to the system trash.";
            } else if (result == DESKTOP_ERROR) {
                status = app->error;
            } else {
                status = files_same(&project) ? "Project remains in its folder." :
                                                "Project no longer at this path. Check the trash.";
            }
        }
    }
    files_unlock(lock);
    app->view.status = status;
    refresh(app, NULL);
}

static bool prepare_build(launcher *app) {
    // Leave space for paths generated by CMake and Visual Studio.
    static const char profile[] = OLIVIA_TOOLCHAIN "-" OLIVIA_CONFIG;
    const char *parts[] = {profile, app->source.id, app->source.path};
    uint64_t hash = UINT64_C(14695981039346656037);
    for (size_t i = 0; i < sizeof parts / sizeof *parts; ++i) {
        for (const char *p = parts[i]; *p; ++p) {
            hash = (hash ^ (unsigned char)*p) * UINT64_C(1099511628211);
        }
        hash *= UINT64_C(1099511628211);
    }
    char key[BUILD_KEY_BYTES];
    snprintf(key, sizeof key, "%016llx", (unsigned long long)hash);
    return files_join(app->build, app->cache, key) && files_supported(app->build, BUILD_RESERVE) &&
           files_ensure(app->cache) && files_build(app->build, &app->source, profile);
}

static void finish(launcher *app, const char *status, bool retry) {
    if (app->lock) {
        files_unlock(app->lock);
        app->lock = 0;
    }
    app->view.busy = false;
    app->view.retry = retry;
    app->view.status = status;
    refresh(app, app->opened ? &app->source : NULL);
}

static void run(launcher *app, stage step) {
    const char *args[24];
    size_t n = 0;
    char editor[PATH_BYTES];
    if (!files_same(&app->source) || !files_source(app->source.path)) {
        finish(app, "Source folder changed. Choose the project again.", false);
        return;
    }
    app->step = step;
    switch (step) {
    case CONFIGURE:
        app->view.status = "Configuring the project with CMake…";
        args[n++] = OLIVIA_CMAKE;
        args[n++] = "-S";
        args[n++] = app->source.path;
        args[n++] = "-B";
        args[n++] = app->build;
        args[n++] = "-G";
        args[n++] = OLIVIA_GENERATOR;
        if (OLIVIA_PLATFORM[0]) {
            args[n++] = "-A";
            args[n++] = OLIVIA_PLATFORM;
        }
        if (OLIVIA_TOOLSET[0]) {
            args[n++] = "-T";
            args[n++] = OLIVIA_TOOLSET;
        }
        if (OLIVIA_INSTANCE[0]) {
            args[n++] = "-DCMAKE_GENERATOR_INSTANCE=" OLIVIA_INSTANCE;
        }
        if (!strstr(OLIVIA_GENERATOR, "Visual Studio")) {
            args[n++] = "-DCMAKE_C_COMPILER=" OLIVIA_COMPILER;
        }
        if (!OLIVIA_MULTI) {
            args[n++] = "-DCMAKE_BUILD_TYPE=" OLIVIA_CONFIG;
        }
        args[n++] = "-DOLIVIA_ROOT=" OLIVIA_CHECKOUT;
        args[n++] = "-DOLIVIA_BUILD_EDITOR=ON";
        args[n++] = "-DBUILD_TESTING=OFF";
        break;
    case COMPILE:
        app->view.status = "Building Olivia Editor and the game module…";
        args[n++] = OLIVIA_CMAKE;
        args[n++] = "--build";
        args[n++] = app->build;
        args[n++] = "--config";
        args[n++] = OLIVIA_CONFIG;
        args[n++] = "--target";
        args[n++] = "olivia_editor";
        args[n++] = "olivia_module";
        break;
    case EDIT:
        app->prefix = 0;
        app->view.status = "Starting Olivia Editor…";
        if (!files_read(app->build, "editor-" OLIVIA_CONFIG ".txt", editor)) {
            finish(app, "Editor path missing. Check the Olivia checkout and project targets.", true);
            return;
        }
        editor[strcspn(editor, "\r\n")] = 0;
#ifdef _WIN32
        for (char *p = editor; *p; ++p) {
            if (*p == '/') {
                *p = '\\';
            }
        }
#endif
        if (!files_supported(editor, 0)) {
            finish(app, "Invalid editor path. Check the build directory.", true);
            return;
        }
        args[n++] = editor;
        args[n++] = app->build;
        break;
    }
    args[n] = NULL;
    app->view.busy = process_start(&app->job, args);
    if (!app->view.busy) {
        finish(app, step == EDIT ? "Could not start Olivia Editor." : "Could not start CMake.", true);
    }
}

static void open_project(launcher *app, const folder *project) {
    if (!files_supported(project->path, 32) || !files_same(project) || !files_source(project->path)) {
        app->view.status = "Choose a shorter source folder with CMakeLists.txt, outside a build tree.";
        return;
    }
    if (!known(app, project)) {
        char prompt[PATH_BYTES + 200];
        snprintf(prompt, sizeof prompt,
                 "Opening runs this project's build scripts and native code. Only open projects you trust.\n\n%s",
                 project->path);
        if (!ui_confirm(app->owner, "Trust and open project?", prompt, false)) {
            app->view.status = "Open canceled.";
            return;
        }
    }
    app->source = *project;
    app->log[0] = 0;
    app->opened = app->saved = false;
    app->lock = files_lock(app->settings, project);
    if (!app->lock) {
        finish(app, "Project in use or lock unavailable. Close its editor and retry.", true);
    } else if (!files_same(project)) {
        finish(app, "Source folder changed. Choose the project again.", false);
    } else if (!prepare_build(app)) {
        finish(app, "Cannot prepare build cache. Check path length, permissions and cache contents.", true);
    } else {
        run(app, CONFIGURE);
    }
}

// Read the first-frame diagnostic only from this editor process. Lines can
// span polls. A project name in a compiler message cannot establish trust.
static bool reached_edit(launcher *app, const char *output) {
    static const char line[] = "Opened Edit ";
    for (; *output; ++output) {
        if (*output == '\n') {
            app->prefix = 0;
        } else if (app->prefix < sizeof line - 1 && *output == line[app->prefix]) {
            if (++app->prefix == sizeof line - 1) {
                return true;
            }
        } else {
            app->prefix = sizeof line;
        }
    }
    return false;
}

bool launcher_tick(launcher *app) {
    if (!app->view.busy) {
        return false;
    }
    char output[OUTPUT_BYTES];
    process_result result = process_poll(&app->job, output);
    if (*output) {
        size_t length = strlen(app->log), n = strlen(output);
        if (length + n >= sizeof app->log) {
            size_t keep = sizeof app->log - n - 1;
            memmove(app->log, app->log + length - keep, keep);
            length = keep;
        }
        memcpy(app->log + length, output, n + 1);
        if (app->step == EDIT && !app->opened && reached_edit(app, output)) {
            app->opened = true;
            app->saved = files_same(&app->source) && remember(app, &app->source);
            app->view.status = "Olivia Editor running. Close the editor to manage projects.";
        }
    }
    if (result == RUNNING) {
        return output[0] != 0;
    }
    if (result == FAILED_EXIT) {
        finish(app, app->step == CONFIGURE ? "Configuration failed. Check CMake diagnostics and retry." :
                    app->step == COMPILE ? "Build failed. Fix the errors and retry." :
                                           "Editor failed. Check diagnostics and retry.", true);
    } else if (app->step == CONFIGURE) {
        run(app, COMPILE);
    } else if (app->step == COMPILE) {
        run(app, EDIT);
    } else if (!app->opened) {
        finish(app, "Editor closed before reaching Edit. Check diagnostics and retry.", true);
    } else {
        finish(app, app->saved ? "Editor closed." : "Editor closed. Could not save the project identity.", false);
    }
    return true;
}

static void choose(launcher *app, bool existing) {
    char path[PATH_BYTES];
    folder picked;
    desktop_result result = native_pick(app->owner, existing ? "Open existing project" :
                                        "Choose projects folder", path, app->error);
    if (result == DESKTOP_CANCEL) {
        return;
    }
    if (result == DESKTOP_ERROR) {
        app->view.status = app->error;
    } else if (!files_folder(&picked, path)) {
        app->view.status = "Choose an accessible local folder without links or unsupported path characters.";
    } else if (existing) {
        open_project(app, &picked);
    } else {
        folder prior = app->root;
        app->root = picked;
        if (!refresh(app, &picked)) {
            app->root = prior;
            refresh(app, NULL);
            app->view.status = "Cannot read that folder. Choose another projects folder.";
        } else {
            app->view.status = files_write(app->settings, "root", path) ?
                "Select a project or create a new one." : "Could not save the projects folder for next time.";
        }
    }
}

void launcher_action(launcher *app, action command, const char *name) {
    if (app->view.busy) {
        return;
    }
    if (command == REFRESH) {
        refresh(app, NULL);
        return;
    }
    bool retry = app->view.retry;
    app->view.retry = false;
    switch (command) {
    case CHOOSE:
    case EXISTING:
        choose(app, command == EXISTING);
        break;
    case CREATE:
        create(app, name);
        break;
    case TRASH:
    case OPEN:
        if (app->view.selected < app->view.count) {
            folder *project = &app->projects[app->view.selected];
            if (command == TRASH) {
                trash(app);
            } else if (direct(app, project)) {
                open_project(app, project);
            } else {
                app->view.status = "Project changed. Select a project again.";
                refresh(app, NULL);
            }
        }
        break;
    case RETRY:
        if (retry) {
            open_project(app, &app->source);
        }
        break;
    case REFRESH:
        break;
    }
}
