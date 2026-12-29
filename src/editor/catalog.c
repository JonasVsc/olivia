#define _POSIX_C_SOURCE 200809L
#define _CRT_SECURE_NO_WARNINGS
#include "catalog.h"
#include "../platform/asset.h"

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wchar.h>
#define extension_compare _stricmp

// The CRT compares UTF-8 bytes in the default C locale. Windows compares
// names in UTF-16, including after a case-only rename of an accented file.
static int path_compare(const char *a, const char *b) {
    wchar_t left[ASSET_PATH_CAPACITY], right[ASSET_PATH_CAPACITY];
    const bool have_left = asset_utf16(a, left);
    const bool have_right = asset_utf16(b, right);
    if (!have_left || !have_right) {
        return have_left == have_right ? strcmp(a, b) : have_left ? 1 : -1;
    }
    return CompareStringOrdinal(left, -1, right, -1, TRUE) - CSTR_EQUAL;
}
#else
#include <dirent.h>
#include <fcntl.h>
#include <strings.h>
#include <sys/stat.h>
#define path_compare strcmp
#define extension_compare strcasecmp
#endif

bool catalog_same_path(const char *a, const char *b) {
    return path_compare(a, b) == 0;
}

void catalog_close(catalog *list) {
    for (size_t i = 0; i < list->count; ++i) {
        free((void *)list->items[i].path);
    }
    free(list->items);
    *list = (catalog){0};
}

static bool append(catalog *list, const char *root, asset_kind kind, const char *path,
                   const char *source, const char *name) {
    if (list->count == list->capacity) {
        if (list->capacity > SIZE_MAX / sizeof(catalog_item) / 2) {
            return false;
        }
        const size_t capacity = list->capacity ? list->capacity * 2 : 32;
        catalog_item *items = realloc(list->items, capacity * sizeof *items);
        if (!items) {
            return false;
        }
        list->items = items;
        list->capacity = capacity;
    }
    // Each of these strings fits in ASSET_PATH_CAPACITY bytes.
    const size_t length = strlen(path) + 1;
    const size_t extra = source ? strlen(source) + 1 : 0;
    char *copy = malloc(length + extra + (name ? strlen(name) + 1 : 0));
    if (!copy) {
        return false;
    }
    memcpy(copy, path, length);
    const char *label = strrchr(copy, '/');
    label = label ? label + 1 : copy;
    const size_t prefix = strlen(root);
    if (!strncmp(copy, root, prefix) && copy[prefix] == '/') {
        label = copy + prefix + 1;
    }
    catalog_item item = {.kind = kind, .path = copy, .label = label};
    if (source) {
        item.source = memcpy(copy + length, source, extra);
        item.name = strcpy(copy + length + extra, name);
    }
    list->items[list->count++] = item;
    return true;
}

static bool line(FILE *file, char *out) {
    if (!fgets(out, ASSET_PATH_CAPACITY, file)) {
        return false;
    }
    const size_t n = strcspn(out, "\r\n");
    if (!n || !out[n]) {
        return false;
    }
    out[n] = 0;
    return true;
}

static bool read_manifest(catalog *list, FILE *file, char *root) {
    if (!line(file, root)) {
        return false;
    }
    char tag[ASSET_PATH_CAPACITY], path[ASSET_PATH_CAPACITY];
    char name[ASSET_PATH_CAPACITY], source[ASSET_PATH_CAPACITY];
    for (;;) {
        const int first = fgetc(file);
        if (first == EOF) {
            return !ferror(file);
        }
        if (ungetc(first, file) == EOF || !line(file, tag)) {
            return false;
        }
        if (!strcmp(tag, "scene")) {
            if (!line(file, path) || !append(list, root, ASSET_SCENE, path, NULL, NULL)) {
                return false;
            }
        } else if (!strcmp(tag, "mesh")) {
            if (!line(file, name) || !line(file, path) || !line(file, source) ||
                !append(list, root, ASSET_MESH, path, source, name) ||
                !append(list, root, ASSET_GLB, source, NULL, NULL)) {
                return false;
            }
        } else {
            return false;
        }
    }
}

// Keep directory traversal off the call stack. Close each search handle
// before visiting children, and never descend through symbolic links.
typedef struct directory {
    struct directory *next;
    char path[];
} directory;

typedef struct search {
    catalog *list;
    const char *root;
    directory *pending;
} search;

static bool enqueue(search *s, const char *path) {
    const size_t size = strlen(path) + 1;
    directory *dir = malloc(sizeof *dir + size);
    if (!dir) {
        return false;
    }
    dir->next = s->pending;
    memcpy(dir->path, path, size);
    s->pending = dir;
    return true;
}

static bool visit(search *s, const char *parent, const char *name, bool folder) {
    if (name[0] == '.' || (folder && (!path_compare(name, "build") ||
        !path_compare(name, "CMakeFiles") || !path_compare(name, "node_modules")))) {
        return true;
    }
    char path[ASSET_PATH_CAPACITY];
    const int n = snprintf(path, sizeof path, "%s/%s", parent, name);
    if (n < 0 || (size_t)n >= sizeof path) {
        return false;
    }
    if (folder) {
        return enqueue(s, path);
    }
    const char *ext = strrchr(name, '.');
    static const char *const types[] = {
        [ASSET_MESH] = ".omesh", [ASSET_SCENE] = ".oscene",
        [ASSET_BLEND] = ".blend", [ASSET_GLB] = ".glb",
    };
    for (size_t i = 0; ext && i < sizeof types / sizeof *types; ++i) {
        if (!extension_compare(ext, types[i])) {
            return append(s->list, s->root, (asset_kind)i, path, NULL, NULL);
        }
    }
    return true;
}

static bool scan(search *s, const char *path) {
    char child[ASSET_PATH_CAPACITY];
    const int n = snprintf(child, sizeof child, "%s/CMakeCache.txt", path);
    if (n < 0 || (size_t)n >= sizeof child) {
        return false;
    }
#ifdef _WIN32
    wchar_t pattern[ASSET_PATH_CAPACITY];
    if (!asset_utf16(child, pattern)) {
        return false;
    }
    if (GetFileAttributesW(pattern) != INVALID_FILE_ATTRIBUTES) {
        return true;
    }
    wcscpy(wcsrchr(pattern, L'/') + 1, L"*");
    WIN32_FIND_DATAW entry;
    HANDLE handle = FindFirstFileW(pattern, &entry);
    if (handle == INVALID_HANDLE_VALUE) {
        return GetLastError() == ERROR_FILE_NOT_FOUND;
    }
    bool ok = true;
    do {
        if (entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
            continue;
        }
        if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, entry.cFileName, -1,
                                 child, sizeof child, NULL, NULL) ||
            !visit(s, path, child, (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)) {
            ok = false;
            break;
        }
    } while (FindNextFileW(handle, &entry));
    ok = ok && GetLastError() == ERROR_NO_MORE_FILES;
    FindClose(handle);
    return ok;
#else
    struct stat info;
    if (!lstat(child, &info)) {
        return true;
    }
    DIR *dir = opendir(path);
    if (!dir) {
        return false;
    }
    bool ok = true;
    for (;;) {
        errno = 0;
        const struct dirent *entry = readdir(dir);
        if (!entry) {
            ok = errno == 0;
            break;
        }
        if (entry->d_name[0] == '.') {
            continue;
        }
        if (fstatat(dirfd(dir), entry->d_name, &info, AT_SYMLINK_NOFOLLOW) ||
            ((S_ISREG(info.st_mode) || S_ISDIR(info.st_mode)) &&
             !visit(s, path, entry->d_name, S_ISDIR(info.st_mode)))) {
            ok = false;
            break;
        }
    }
    closedir(dir);
    return ok;
#endif
}

static int by_path(const void *a, const void *b) {
    const catalog_item *left = a, *right = b;
    const int order = path_compare(left->path, right->path);
    // Prefer the registration if a source directory also contains its output.
    return order ? order : (right->source != NULL) - (left->source != NULL);
}

static int by_label(const void *a, const void *b) {
    const catalog_item *left = a, *right = b;
    if (left->kind != right->kind) {
        return (int)left->kind - (int)right->kind;
    }
    const int order = strcmp(left->label, right->label);
    return order ? order : by_path(a, b);
}

bool catalog_load(catalog *list, const char *manifest) {
    catalog_close(list);
    FILE *file = asset_read_path(manifest);
    if (!file) {
        return false;
    }
    char root[ASSET_PATH_CAPACITY];
    search s = {.list = list, .root = root};
    bool ok = read_manifest(list, file, root);
    ok = !fclose(file) && ok && enqueue(&s, root);
    while (s.pending) {
        directory *dir = s.pending;
        s.pending = dir->next;
        ok = ok && scan(&s, dir->path);
        free(dir);
    }
    if (!ok) {
        catalog_close(list);
        return false;
    }
    if (list->count > 1) {
        qsort(list->items, list->count, sizeof *list->items, by_path);
        size_t count = 1;
        for (size_t i = 1; i < list->count; ++i) {
            catalog_item item = list->items[i];
            if (catalog_same_path(list->items[count - 1].path, item.path)) {
                free((void *)item.path);
            } else {
                list->items[count++] = item;
            }
        }
        list->count = count;
        qsort(list->items, count, sizeof *list->items, by_label);
    }
    return true;
}
