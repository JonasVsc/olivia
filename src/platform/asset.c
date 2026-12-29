#define _POSIX_C_SOURCE 200809L
#define _CRT_SECURE_NO_WARNINGS
#include "asset.h"

#include <errno.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wchar.h>

bool asset_utf16(const char *path, wchar_t *out) {
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, out, ASSET_PATH_CAPACITY)) {
        errno = GetLastError() == ERROR_INSUFFICIENT_BUFFER ? ENAMETOOLONG : EILSEQ;
        return false;
    }
    return true;
}
#else
#include <unistd.h>
#endif

FILE *asset_read_path(const char *path) {
#ifdef _WIN32
    wchar_t wide[ASSET_PATH_CAPACITY];
    return asset_utf16(path, wide) ? _wfopen(wide, L"rb") : NULL;
#else
    return fopen(path, "rb");
#endif
}

FILE *asset_open(const char *name, char *label) {
#ifdef _WIN32
    wchar_t path[ASSET_PATH_CAPACITY];
    const DWORD n = GetModuleFileNameW(NULL, path, ASSET_PATH_CAPACITY);
    wchar_t *slash = n && n < ASSET_PATH_CAPACITY ? wcsrchr(path, L'\\') : NULL;
#else
    char *path = label;
    const ssize_t n = readlink("/proc/self/exe", path, ASSET_PATH_CAPACITY);
    char *slash = NULL;
    if (n > 0 && n < ASSET_PATH_CAPACITY) {
        path[n] = '\0';
        slash = strrchr(path, '/');
    }
#endif
    const size_t length = strlen(name);
    if (!slash || length >= ASSET_PATH_CAPACITY - (size_t)(slash + 1 - path)) {
        fprintf(stderr, "Cannot resolve %s beside executable.\n", name);
        return NULL;
    }
    for (size_t i = 0; i <= length; ++i) {
        slash[i + 1] = name[i];
    }
#ifdef _WIN32
    if (!WideCharToMultiByte(CP_UTF8, 0, path, -1, label, ASSET_PATH_BYTES, NULL, NULL)) {
        fprintf(stderr, "Cannot encode the path to %s.\n", name);
        return NULL;
    }
    FILE *file = _wfopen(path, L"rb");
#else
    FILE *file = fopen(path, "rb");
#endif
    if (!file) {
        perror(label);
    }
    return file;
}
