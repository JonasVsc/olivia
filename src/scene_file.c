#define _CRT_SECURE_NO_WARNINGS
#include "scene_file.h"
#include "platform/asset.h"

#include <errno.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

bool scene_file_load(scene *out, const char *path, const char *asset, bool packaged) {
    char label[ASSET_PATH_BYTES];
    FILE *file = packaged ? asset_open(path, label) : asset_read_path(path);
    if (!file) {
        if (!packaged) {
            perror(path);
        }
        return false;
    }
    // One extra byte detects a suffix even on a maximum-length scene.
    unsigned char bytes[SCENE_MAX_BYTES + 1];
    const size_t length = fread(bytes, 1, sizeof bytes, file);
    const bool failed = ferror(file) != 0;
    const char *error = fclose(file) || failed ? "Cannot read scene" :
                        scene_decode(out, bytes, length, asset);
    if (error) {
        fprintf(stderr, "%s: %s\n", packaged ? label : path, error);
    }
    return !error;
}

bool scene_file_save(const scene *s, const char *path) {
    unsigned char bytes[SCENE_MAX_BYTES];
    const size_t length = scene_encode(s, bytes);
    FILE *old = asset_read_path(path);
    if (old) {
        unsigned char previous[SCENE_MAX_BYTES + 1];
        const size_t n = fread(previous, 1, sizeof previous, old);
        const bool failed = ferror(old) != 0;
        if (fclose(old) || failed) {
            fprintf(stderr, "%s: Cannot read previous scene\n", path);
            return false;
        }
        if (n == length && !memcmp(previous, bytes, n)) {
            return true;
        }
    } else if (errno != ENOENT) {
        perror(path);
        return false;
    }

    char temporary[ASSET_PATH_CAPACITY + sizeof ".tmp"];
    const int n = snprintf(temporary, sizeof temporary, "%s.tmp", path);
    if (n < 0 || (size_t)n >= sizeof temporary) {
        fprintf(stderr, "%s: Scene path too long\n", path);
        return false;
    }
    // Use an exclusive sibling. Never truncate or remove another writer's file.
#ifdef _WIN32
    wchar_t sibling[ASSET_PATH_CAPACITY], destination[ASSET_PATH_CAPACITY];
    if (!asset_utf16(temporary, sibling) || !asset_utf16(path, destination)) {
        perror(path);
        return false;
    }
    FILE *file = _wfopen(sibling, L"wbx");
#else
    FILE *file = fopen(temporary, "wbx");
#endif
    if (!file) {
        perror(temporary);
        return false;
    }
    const size_t written = fwrite(bytes, 1, length, file);
    if (fclose(file) || written != length) {
        fprintf(stderr, "%s: Cannot finish scene\n", temporary);
#ifdef _WIN32
    } else if (MoveFileExW(sibling, destination, MOVEFILE_REPLACE_EXISTING)) {
        return true;
    } else {
        fprintf(stderr, "%s: Cannot replace scene (Windows error %lu)\n", path, GetLastError());
    }
    _wremove(sibling);
#else
    } else if (!rename(temporary, path)) {
        return true;
    } else {
        perror(path);
    }
    remove(temporary);
#endif
    return false;
}
