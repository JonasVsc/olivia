#define _POSIX_C_SOURCE 200809L
#define _CRT_SECURE_NO_WARNINGS
#include "reload.h"
#include "../ui/core.h"
#include "../platform/asset.h"
#include "../platform/platform.h"
#include "../scene_file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define EXTENSION ".dll"
static HANDLE worker;
static LONG volatile stopping;
static void *volatile ready, *volatile retired, *volatile prepared;

static asset_update *exchange_asset(asset_update *update) {
    return InterlockedExchangePointer(&prepared, update);
}

static module *exchange_retired(module *image) {
    return InterlockedExchangePointer(&retired, image);
}

static module *exchange(module *image) {
    return InterlockedExchangePointer(&ready, image);
}

static uint64_t modified(const char *path) {
    wchar_t wide[ASSET_PATH_CAPACITY];
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!asset_utf16(path, wide) || !GetFileAttributesExW(wide, GetFileExInfoStandard, &data)) {
        return 0;
    }
    return ((uint64_t)data.ftLastWriteTime.dwHighDateTime << 32) |
           data.ftLastWriteTime.dwLowDateTime;
}
#else
#include <dlfcn.h>
#include <pthread.h>
#include <stdatomic.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#define EXTENSION ".so"
static pthread_t worker;
static atomic_bool stopping;
static _Atomic(module *) ready, retired;
static _Atomic(asset_update *) prepared;

static asset_update *exchange_asset(asset_update *update) {
    return atomic_exchange(&prepared, update);
}

static module *exchange_retired(module *image) {
    return atomic_exchange(&retired, image);
}

static module *exchange(module *image) {
    return atomic_exchange(&ready, image);
}

static uint64_t modified(const char *path) {
    struct stat info;
    if (stat(path, &info)) {
        return 0;
    }
    return (uint64_t)info.st_mtim.tv_sec * 1000000000 + info.st_mtim.tv_nsec;
}
#endif

enum { MAX_INPUTS = 256, PATH_CAPACITY = 4096 };
static char library[PATH_CAPACITY];
static char scene_path[PATH_CAPACITY];
static const char asset_prefix[] = "olivia_asset_";
static struct {
    char path[PATH_CAPACITY];
    uint64_t stamp;
} inputs[MAX_INPUTS];
static size_t count;

static struct {
    char source[PATH_CAPACITY], binary[PATH_CAPACITY], target[PATH_CAPACITY];
    bool pbr;
    uint64_t stamp;
} asset;

const char *reload_asset_path(void) {
    return asset.source;
}

const char *reload_scene_path(void) {
    return scene_path[0] ? scene_path : NULL;
}

static bool read_line(FILE *file, char *line) {
    if (!fgets(line, PATH_CAPACITY, file)) {
        return false;
    }
    const size_t length = strcspn(line, "\r\n");
    if (!length || !line[length]) {
        return false;
    }
    line[length] = 0;
    return true;
}

static bool read_asset(FILE *file, char *line) {
    // Only a registered identifier enters the shell command. Both paths
    // stay in the manifest and CMake's generated build rules.
    const char *target = line + strlen("asset ");
    const char letters[] = "abcdefghijklmnopqrstuvwxyz";
    if (strncmp(target, asset_prefix, sizeof asset_prefix - 1) ||
        !strspn(target + sizeof asset_prefix - 1, letters) ||
        target[strspn(target, "abcdefghijklmnopqrstuvwxyz0123456789_")]) {
        return false;
    }
    memcpy(asset.target, target, strlen(target) + 1);
    if (!read_line(file, asset.source) || !read_line(file, asset.binary) ||
        !read_line(file, line) || (strcmp(line, "16") && strcmp(line, "20"))) {
        return false;
    }
    asset.pbr = !strcmp(line, "20");
    asset.stamp = modified(asset.source);
    return true;
}

static bool read_project(void) {
    FILE *file = fopen("olivia-" OLIVIA_CONFIG ".txt", "r");
    if (!file) {
        return false;
    }
    bool valid = read_line(file, library) && read_line(file, inputs[0].path);
    if (valid && !strncmp(inputs[0].path, "asset ", 6)) {
        valid = read_asset(file, inputs[0].path) && read_line(file, inputs[0].path);
        if (valid && !strcmp(inputs[0].path, "scene")) {
            valid = read_line(file, scene_path) && read_line(file, inputs[0].path);
        }
    }
    while (valid) {
        inputs[count].stamp = modified(inputs[count].path);
        ++count;
        const int next = fgetc(file);
        if (next == EOF) {
            valid = !ferror(file);
            break;
        }
        ungetc(next, file);
        valid = count < MAX_INPUTS && read_line(file, inputs[count].path);
    }
    fclose(file);
    return valid;
}

void reload_release_asset(asset_update *update) {
    if (update) {
        free(update->file.storage);
        free(update);
    }
}

static asset_update *read_binary(void) {
    asset_update *update = calloc(1, sizeof *update);
    if (!update) {
        fprintf(stderr, "%s: Cannot allocate asset update.\n", asset.binary);
        return NULL;
    }
    FILE *file = asset_read_path(asset.binary);
    const char *error = file ? mesh_file_read(file, &update->file) : "Cannot open asset";
    if (file) {
        fclose(file);
    }
    if (!error && (update->file.surface.draw_count != 0) != asset.pbr) {
        error = "Unexpected asset layout";
    }
    if (error) {
        fprintf(stderr, "%s: %s\n", asset.binary, error);
        reload_release_asset(update);
        return NULL;
    }
    return update;
}

void reload_release(module *image) {
    if (!image) {
        return;
    }
    if (image->handle) {
#ifdef _WIN32
        FreeLibrary(image->handle);
#else
        dlclose(image->handle);
#endif
    }
    remove(image->path);
    free(image);
}

// Never map the linker's output. Publish only a closed, private copy.
static module *load_copy(void) {
    static unsigned serial;
    module *image = calloc(1, sizeof *image);
    if (!image) {
        return NULL;
    }
#ifdef _WIN32
    const unsigned pid = GetCurrentProcessId();
#else
    const unsigned pid = (unsigned)getpid();
#endif
    FILE *source = asset_read_path(library);
    if (!source) {
        perror(library);
        free(image);
        return NULL;
    }
    FILE *copy = NULL;
    for (int attempt = 0; !copy && attempt < 100; ++attempt) {
        snprintf(image->path, sizeof image->path, "./olivia-live-%u-%u" EXTENSION, pid, ++serial);
        copy = fopen(image->path, "wbx");
    }
    if (!copy) {
        fclose(source);
        free(image);
        return NULL;
    }
    char bytes[16384];
    size_t n;
    while ((n = fread(bytes, 1, sizeof bytes, source)) != 0) {
        if (fwrite(bytes, 1, n, copy) != n) {
            break;
        }
    }
    const bool complete = fclose(copy) == 0 && !n && !ferror(source);
    fclose(source);
    if (!complete) {
        reload_release(image);
        return NULL;
    }

#ifdef _WIN32
    wchar_t wide[ASSET_PATH_CAPACITY];
    image->handle = asset_utf16(image->path, wide) ? LoadLibraryW(wide) : NULL;
    olivia_query_fn query = image->handle ?
        (olivia_query_fn)GetProcAddress(image->handle, "olivia_query") : NULL;
#else
    image->handle = dlopen(image->path, RTLD_NOW | RTLD_LOCAL);
    olivia_query_fn query = image->handle ? (olivia_query_fn)dlsym(image->handle, "olivia_query") : NULL;
#endif
    if (!query) {
        fputs("Cannot load module or find olivia_query.\n", stderr);
        reload_release(image);
        return NULL;
    }
#ifdef _WIN32
    ui_query_fn controls = (ui_query_fn)GetProcAddress(image->handle, "olivia_ui_query");
#else
    ui_query_fn controls = (ui_query_fn)dlsym(image->handle, "olivia_ui_query");
#endif
    if (controls) {
        image->ui = controls(OLIVIA_UI_ABI);
        const ui_error error = ui_validate(image->ui);
        if (error.reason) {
            fprintf(stderr, "Rejected game UI %u: %s\n", error.id, error.reason);
            reload_release(image);
            return NULL;
        }
    }
    uint32_t abi = asset.target[0] ? OLIVIA_ASSET_ABI : OLIVIA_PBR_ABI;
    image->api = query(abi);
    while (!asset.target[0] && !image->api && abi > OLIVIA_ABI) {
        image->api = query(--abi);
    }
    if (image->api && image->api->abi != abi) {
        image->api = NULL;
    }
    return image;
}

void reload_retire(module *image) {
    // Bound the backlog even if the worker is still linking another version.
    reload_release(exchange_retired(image));
}

static void scan_asset(void) {
    const uint64_t stamp = modified(asset.source);
    if (stamp == asset.stamp) {
        return;
    }
    asset.stamp = stamp;
    reload_release_asset(exchange_asset(NULL));
    const double begin = platform_time_s();
    const char format[] = "cmake --build . --target %s --config \"" OLIVIA_CONFIG "\"";
    char command[sizeof format + sizeof asset.target];
    snprintf(command, sizeof command, format, asset.target);
    if (!stamp || system(command) != 0) {
        fprintf(stderr, "%s: Asset build failed. Keeping current asset.\n", asset.source);
        return;
    }
    asset_update *update = read_binary();
    if (!update) {
        return;
    }
    // A save during preparation invalidates this result. Leave stamp at
    // the start value so the next scan builds the newer export.
    if (modified(asset.source) != stamp) {
        reload_release_asset(update);
        return;
    }
    update->prepare_ms = (platform_time_s() - begin) * 1000;
    reload_release_asset(exchange_asset(update));
}

static void scan(void) {
    reload_release(exchange_retired(NULL));
    if (asset.target[0]) {
        scan_asset();
    }
    bool changed = false;
    for (size_t i = 0; i < count; ++i) {
        const uint64_t stamp = modified(inputs[i].path);
        changed |= stamp != inputs[i].stamp;
        inputs[i].stamp = stamp;
    }
    if (!changed) {
        return;
    }
    if (system("cmake --build . --target olivia_module --config \"" OLIVIA_CONFIG "\"") != 0) {
        fputs("Build failed. Keeping current game.\n", stderr);
        return;
    }
    module *image = load_copy();
    if (image) {
        for (size_t i = 0; i < count; ++i) {
            if (modified(inputs[i].path) != inputs[i].stamp) {
                reload_release(image);
                return;
            }
        }
        reload_release(exchange(image));
    } else {
        fputs("Module publication failed. Keeping current game.\n", stderr);
    }
}

#ifdef _WIN32
static DWORD WINAPI watch(void *unused) {
    (void)unused;
    while (!InterlockedCompareExchange(&stopping, 0, 0)) {
        Sleep(30);
        scan();
    }
    return 0;
}
#else
static void *watch(void *unused) {
    (void)unused;
    while (!atomic_load(&stopping)) {
        nanosleep(&(struct timespec){.tv_nsec = 30000000}, NULL);
        scan();
    }
    return NULL;
}
#endif

module *reload_open(asset_update **initial_asset, scene *model) {
    if (!read_project()) {
        return NULL;
    }
    if (scene_path[0] &&
        !scene_file_load(model, scene_path, asset.target + sizeof asset_prefix - 1, false)) {
        return NULL;
    }
    module *initial = load_copy();
    if (!initial) {
        return NULL;
    }
    asset_update *update = asset.target[0] ? read_binary() : NULL;
    if (asset.target[0] && !update) {
        reload_release(initial);
        return NULL;
    }
#ifdef _WIN32
    worker = CreateThread(NULL, 0, watch, NULL, 0, NULL);
    if (!worker) {
#else
    if (pthread_create(&worker, NULL, watch, NULL)) {
#endif
        reload_release(initial);
        reload_release_asset(update);
        return NULL;
    }
    *initial_asset = update;
    return initial;
}

asset_update *reload_poll_asset(void) {
#ifdef _WIN32
    if (!InterlockedCompareExchangePointer(&prepared, NULL, NULL)) {
#else
    if (!atomic_load(&prepared)) {
#endif
        return NULL;
    }
    return exchange_asset(NULL);
}

module *reload_poll(void) {
#ifdef _WIN32
    if (!InterlockedCompareExchangePointer(&ready, NULL, NULL)) {
#else
    if (!atomic_load(&ready)) {
#endif
        return NULL;
    }
    return exchange(NULL);
}

void reload_stop(void) {
#ifdef _WIN32
    InterlockedExchange(&stopping, 1);
    WaitForSingleObject(worker, INFINITE);
    CloseHandle(worker);
#else
    atomic_store(&stopping, true);
    pthread_join(worker, NULL);
#endif
    reload_release(exchange(NULL));
    reload_release(exchange_retired(NULL));
    reload_release_asset(exchange_asset(NULL));
}
