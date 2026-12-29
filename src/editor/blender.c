#define _POSIX_C_SOURCE 200809L
#define _CRT_SECURE_NO_WARNINGS
#include "blender.h"
#include "../platform/asset.h"
#include "../scene_file.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wchar.h>
#else
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif

struct blender_job {
    blender_job *next;
#ifdef _WIN32
    HANDLE process;
#else
    pid_t process;
#endif
    char path[];
};

static bool start(blender_job *job, const char *const *args) {
#ifdef _WIN32
    // Every argument is a flag, asset ID or filename. A filename can
    // contain spaces, but cannot contain a quote or end in a separator.
    wchar_t executable[ASSET_PATH_CAPACITY], command[32767];
    if (!asset_utf16(args[0], executable) ||
        !((executable[0] && executable[1] == L':' &&
           (executable[2] == L'/' || executable[2] == L'\\')) ||
          !wcsncmp(executable, L"\\\\", 2) || !wcsncmp(executable, L"//", 2))) {
        return false;
    }
    int used = 0;
    for (size_t i = 0; args[i]; ++i) {
        const char *arg = args[i];
        if (!*arg || strchr(arg, '"') || arg[strlen(arg) - 1] == '\\' || used >= 32763) {
            return false;
        }
        command[used++] = L'"';
        const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, arg, -1,
                                          command + used, 32764 - used);
        if (!n) {
            return false;
        }
        used += n - 1;
        command[used++] = L'"';
        command[used++] = L' ';
    }
    command[used] = 0;
    STARTUPINFOW startup = {.cb = sizeof startup};
    PROCESS_INFORMATION info;
    if (!CreateProcessW(executable, command, NULL, NULL, FALSE, CREATE_NO_WINDOW,
                        NULL, NULL, &startup, &info)) {
        return false;
    }
    CloseHandle(info.hThread);
    job->process = info.hProcess;
    return true;
#else
    return args[0][0] == '/' &&
           !posix_spawn(&job->process, args[0], NULL, NULL, (char *const *)args, environ);
#endif
}

static void release(blender_job *job) {
#ifdef _WIN32
    CloseHandle(job->process);
#endif
    free(job);
}

void blender_close(blender_job *jobs) {
    while (jobs) {
        blender_job *next = jobs->next;
        release(jobs);
        jobs = next;
    }
}

bool blender_poll(blender_job **jobs) {
    bool ok = true;
    while (*jobs) {
        blender_job *job = *jobs;
#ifdef _WIN32
        const DWORD result = WaitForSingleObject(job->process, 0);
        const bool running = result == WAIT_TIMEOUT;
        DWORD code;
        const bool success = result == WAIT_OBJECT_0 && GetExitCodeProcess(job->process, &code) && !code;
#else
        int status;
        const pid_t result = waitpid(job->process, &status, WNOHANG);
        const bool running = !result || (result < 0 && errno == EINTR);
        const bool success = result > 0 && WIFEXITED(status) && !WEXITSTATUS(status);
#endif
        if (running) {
            jobs = &job->next;
            continue;
        }
        if (!success) {
            fprintf(stderr, "%s: Blender exited with an error\n", job->path);
            ok = false;
        }
        *jobs = job->next;
        release(job);
    }
    return ok;
}

static bool readable(const char *path) {
    FILE *file = asset_read_path(path);
    return file && !fclose(file);
}

static bool sibling(char *out, const char *path, const char *stem, const char *suffix) {
    const char *slash = strrchr(path, '/');
    const char *base = slash ? slash + 1 : path;
    const char *dot = strrchr(base, '.');
    const size_t prefix = (size_t)((stem ? base : dot ? dot : path + strlen(path)) - path);
    const int n = snprintf(out, ASSET_PATH_CAPACITY, "%.*s%s%s", (int)prefix, path,
                           stem ? stem : "", suffix);
    return n > 0 && n < ASSET_PATH_CAPACITY;
}

static const char *scene_source(const catalog *list, const char *path, const char *asset, char *glb) {
    for (size_t i = 0; i < list->count; ++i) {
        const catalog_item *item = &list->items[i];
        if (item->name && !strcmp(item->name, asset)) {
            return item->source;
        }
    }
    return sibling(glb, path, asset, ".glb") ? glb : NULL;
}

const char *blender_open(blender_job **jobs, const catalog *list,
                         const catalog_item *item, const char *unsaved) {
    const char *path = item->path;
    const char *blend = NULL, *glb = NULL, *scene_path = NULL;
    char source[ASSET_PATH_CAPACITY], art[ASSET_PATH_CAPACITY];
    scene model;
    if (item->kind == ASSET_SCENE) {
        if (unsaved && catalog_same_path(path, unsaved)) {
            return "Save inspector changes first";
        }
        if (!scene_file_load(&model, path, NULL, false)) {
            return "Cannot read Olivia scene";
        }
        scene_path = path;
        glb = scene_source(list, path, model.asset, source);
    } else if (item->kind == ASSET_MESH) {
        glb = item->source;
        if (!glb && sibling(source, path, NULL, ".glb")) {
            glb = source;
        }
        if (glb && sibling(art, glb, NULL, ".blend") && readable(art)) {
            blend = art;
        }
    } else if (item->kind == ASSET_BLEND) {
        blend = path;
    } else {
        glb = path;
    }
    if (blend ? !readable(blend) : !glb || !readable(glb)) {
        return scene_path ? "Scene mesh GLB not found" : "Asset source not found";
    }
    const char *script = blend ? OLIVIA_TOOLS "/blender.py" : OLIVIA_TOOLS "/blender_scene.py";
    if (!readable(script)) {
        return "Olivia Blender script not found";
    }
#ifdef _WIN32
    char override[ASSET_PATH_BYTES];
    const wchar_t *value = _wgetenv(L"OLIVIA_BLENDER");
    if (value && !WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value, -1,
                                      override, sizeof override, NULL, NULL)) {
        return "Invalid OLIVIA_BLENDER path";
    }
    const char *program = value && *value ? override : OLIVIA_BLENDER_PROGRAM;
#else
    const char *value = getenv("OLIVIA_BLENDER");
    const char *program = value && *value ? value : OLIVIA_BLENDER_PROGRAM;
#endif
    const char *edit[] = {program, "--disable-autoexec", "--python-exit-code", "1", blend,
                          "--python", script, NULL};
    const char *load[] = {program, "--factory-startup", "--disable-autoexec", "--python-exit-code",
                          "1", "--python", script, "--", glb, scene_path, model.asset, NULL};
    const size_t size = strlen(path) + 1;
    blender_job *job = malloc(sizeof *job + size);
    if (!job || !start(job, blend ? edit : load)) {
        free(job);
        return "Cannot start Blender";
    }
    memcpy(job->path, path, size);
    job->next = *jobs;
    *jobs = job;
    return NULL;
}
