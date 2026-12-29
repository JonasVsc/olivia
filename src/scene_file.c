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

static scene_file_result compare_file(const char *path, const unsigned char *bytes, size_t length) {
    FILE *old = asset_read_path(path);
    if (!old) {
        if (errno == ENOENT) {
            return SCENE_FILE_CHANGED;
        }
        perror(path);
        return SCENE_FILE_ERROR;
    }
    unsigned char previous[SCENE_MAX_BYTES + 1];
    const size_t n = fread(previous, 1, sizeof previous, old);
    const bool failed = ferror(old) != 0;
    if (fclose(old) || failed) {
        fprintf(stderr, "%s: Cannot read previous scene\n", path);
        return SCENE_FILE_ERROR;
    }
    return n == length && !memcmp(previous, bytes, n) ? SCENE_FILE_OK : SCENE_FILE_CHANGED;
}

static scene_file_result replace_file(const char *path, const unsigned char *bytes, size_t length,
                                      const unsigned char *saved, size_t saved_size) {
    char temporary[ASSET_PATH_CAPACITY + sizeof ".tmp"];
    const int n = snprintf(temporary, sizeof temporary, "%s.tmp", path);
    if (n < 0 || (size_t)n >= sizeof temporary) {
        fprintf(stderr, "%s: Scene path too long\n", path);
        return SCENE_FILE_ERROR;
    }
    // Use an exclusive sibling. Never truncate or remove another writer's file.
#ifdef _WIN32
    wchar_t sibling[ASSET_PATH_CAPACITY], destination[ASSET_PATH_CAPACITY];
    if (!asset_utf16(temporary, sibling) || !asset_utf16(path, destination)) {
        perror(path);
        return SCENE_FILE_ERROR;
    }
    FILE *file = _wfopen(sibling, L"wbx");
#else
    FILE *file = fopen(temporary, "wbx");
#endif
    if (!file) {
        perror(temporary);
        return SCENE_FILE_ERROR;
    }
    // Both Blender and the inspector own this sibling while checking the
    // previous version. Comparing before claiming it would race another save.
    scene_file_result result = saved ? compare_file(path, saved, saved_size) : SCENE_FILE_OK;
    const bool failed = result == SCENE_FILE_OK && fwrite(bytes, 1, length, file) != length;
    if (fclose(file) || failed) {
        fprintf(stderr, "%s: Cannot finish scene\n", temporary);
        result = SCENE_FILE_ERROR;
    } else if (result == SCENE_FILE_CHANGED) {
        fprintf(stderr, "%s: Scene changed on disk. Reopen the project before saving.\n", path);
    } else if (result == SCENE_FILE_OK) {
#ifdef _WIN32
        if (MoveFileExW(sibling, destination, MOVEFILE_REPLACE_EXISTING)) {
            return SCENE_FILE_OK;
        }
        fprintf(stderr, "%s: Cannot replace scene (Windows error %lu)\n", path, GetLastError());
#else
        if (!rename(temporary, path)) {
            return SCENE_FILE_OK;
        }
        perror(path);
#endif
        result = SCENE_FILE_ERROR;
    }
#ifdef _WIN32
    _wremove(sibling);
#else
    remove(temporary);
#endif
    return result;
}

bool scene_file_save(const scene *s, const char *path) {
    unsigned char bytes[SCENE_MAX_BYTES];
    const size_t length = scene_encode(s, bytes);
    const scene_file_result result = compare_file(path, bytes, length);
    if (result != SCENE_FILE_CHANGED) {
        return result == SCENE_FILE_OK;
    }
    return replace_file(path, bytes, length, NULL, 0) == SCENE_FILE_OK;
}

scene_file_result scene_file_save_checked(const scene *s, const char *path,
                                          const unsigned char *saved, size_t saved_size) {
    if (!saved || !saved_size || saved_size > SCENE_MAX_BYTES) {
        return SCENE_FILE_ERROR;
    }
    unsigned char bytes[SCENE_MAX_BYTES];
    const size_t length = scene_encode(s, bytes);
    if (saved_size == length && !memcmp(bytes, saved, length)) {
        return compare_file(path, saved, length);
    }
    return replace_file(path, bytes, length, saved, saved_size);
}
