#define _POSIX_C_SOURCE 200809L
#define _CRT_SECURE_NO_WARNINGS
#include "reload.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <direct.h>
#define EXTENSION ".dll"
static HANDLE worker;
static LONG volatile stopping;
static void *volatile ready, *volatile retired;

static module *exchange_retired(module *image) {
    return InterlockedExchangePointer(&retired, image);
}

static module *exchange(module *image) {
    return InterlockedExchangePointer(&ready, image);
}

static uint64_t modified(const char *path) {
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &data)) {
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
static struct {
    char path[PATH_CAPACITY];
    uint64_t stamp;
} inputs[MAX_INPUTS];
static size_t count;

static bool read_project(void) {
    FILE *file = fopen("olivia-" OLIVIA_CONFIG ".txt", "r");
    if (!file) {
        return false;
    }
    char *line = library;
    while (fgets(line, PATH_CAPACITY, file)) {
        const size_t length = strcspn(line, "\r\n");
        if (!length || !line[length]) {
            fclose(file);
            return false;
        }
        line[length] = 0;
        if (line != library) {
            inputs[count].stamp = modified(line);
            if (++count == MAX_INPUTS) {
                break;
            }
        }
        line = inputs[count].path;
    }
    const bool valid = count && !ferror(file) && fgetc(file) == EOF;
    fclose(file);
    return valid;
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
    FILE *source = fopen(library, "rb");
    if (!source) {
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
    image->handle = LoadLibraryA(image->path);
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
    uint32_t abi = OLIVIA_PBR_ABI;
    image->api = query(abi);
    if (!image->api) {
        abi = OLIVIA_MESH_ABI;
        image->api = query(abi);
    }
    if (!image->api) {
        abi = OLIVIA_ABI;
        image->api = query(abi);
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

static void scan(void) {
    reload_release(exchange_retired(NULL));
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

module *reload_open(const char *directory) {
#ifdef _WIN32
    if (_chdir(directory)) {
#else
    if (chdir(directory)) {
#endif
        return NULL;
    }
    if (!read_project()) {
        return NULL;
    }
    module *initial = load_copy();
    if (!initial) {
        return NULL;
    }
#ifdef _WIN32
    worker = CreateThread(NULL, 0, watch, NULL, 0, NULL);
    if (!worker) {
#else
    if (pthread_create(&worker, NULL, watch, NULL)) {
#endif
        reload_release(initial);
        return NULL;
    }
    return initial;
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
}
