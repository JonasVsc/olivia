#define _GNU_SOURCE
#define _CRT_SECURE_NO_WARNINGS
#include "files.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STAGING ".olivia-new-"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static bool wide(const char *path, wchar_t *out) {
    return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, out, PATH_BYTES) > 0;
}

static bool utf8(const wchar_t *path, char *out) {
    return WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, path, -1, out, PATH_BYTES, NULL, NULL) > 0;
}

static bool absolute(const char *path) {
    return path[0] && path[1] == ':' && path[2] == '\\';
}

static bool identity(const char *path, bool directory, char *id) {
    wchar_t w[PATH_BYTES];
    if (!wide(path, w)) {
        return false;
    }
    HANDLE handle = CreateFileW(w, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE |
        FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (handle == INVALID_HANDLE_VALUE) {
        return false;
    }
    BY_HANDLE_FILE_INFORMATION info;
    const bool ok = GetFileInformationByHandle(handle, &info);
    CloseHandle(handle);
    if (!ok || (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
        !!(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != directory) {
        return false;
    }
    if (id) {
        snprintf(id, 80, "%08lx%08lx%08lx%08lx%08lx", info.dwVolumeSerialNumber,
                 info.nFileIndexHigh, info.nFileIndexLow, info.ftCreationTime.dwHighDateTime,
                 info.ftCreationTime.dwLowDateTime);
    }
    return true;
}

static bool absent(const char *path) {
    wchar_t w[PATH_BYTES];
    return wide(path, w) && GetFileAttributesW(w) == INVALID_FILE_ATTRIBUTES &&
           GetLastError() == ERROR_FILE_NOT_FOUND;
}

static FILE *open_file(const char *path, bool write) {
    wchar_t w[PATH_BYTES];
    return wide(path, w) ? _wfopen(w, write ? L"wbx" : L"rb") : NULL;
}

static bool make_dir(const char *path) {
    wchar_t w[PATH_BYTES];
    return wide(path, w) && CreateDirectoryW(w, NULL);
}

static bool publish(const char *from, const char *to, bool replace) {
    wchar_t a[PATH_BYTES], b[PATH_BYTES];
    return wide(from, a) && wide(to, b) &&
           MoveFileExW(a, b, replace ? MOVEFILE_REPLACE_EXISTING : 0);
}

static void discard(const char *path, bool directory) {
    wchar_t w[PATH_BYTES];
    if (wide(path, w)) {
        if (directory) {
            RemoveDirectoryW(w);
        } else {
            DeleteFileW(w);
        }
    }
}

intptr_t files_lock(const char *dir, const folder *project) {
    char path[PATH_BYTES], name[96];
    wchar_t w[PATH_BYTES];
    snprintf(name, sizeof name, "%s.lock", project->id);
    if (!files_join(path, dir, name) || !wide(path, w)) {
        return 0;
    }
    SECURITY_ATTRIBUTES security = {sizeof security, NULL, TRUE};
    HANDLE lock = CreateFileW(w, GENERIC_WRITE, 0, &security, OPEN_ALWAYS,
                              FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    return lock == INVALID_HANDLE_VALUE ? 0 : (intptr_t)lock;
}

void files_unlock(intptr_t token) {
    CloseHandle((HANDLE)token);
}

bool files_list(const folder *root, bool (*visit)(void *, const char *), void *context) {
    char pattern[PATH_BYTES], name[PATH_BYTES];
    wchar_t w[PATH_BYTES];
    if (!files_join(pattern, root->path, "*") || !wide(pattern, w)) {
        return false;
    }
    WIN32_FIND_DATAW info;
    HANDLE find = FindFirstFileW(w, &info);
    if (find == INVALID_HANDLE_VALUE) {
        return GetLastError() == ERROR_FILE_NOT_FOUND;
    }
    bool ok = true;
    do {
        if ((info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
            !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
            utf8(info.cFileName, name) && !visit(context, name)) {
            ok = false;
            break;
        }
    } while (FindNextFileW(find, &info));
    ok = ok && GetLastError() == ERROR_NO_MORE_FILES;
    FindClose(find);
    return ok;
}
#else
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <glib.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

static bool absolute(const char *path) {
    return path[0] == '/';
}

static bool identity(const char *path, bool directory, char *id) {
    struct statx info;
    if (statx(AT_FDCWD, path, AT_SYMLINK_NOFOLLOW, STATX_BASIC_STATS | STATX_BTIME, &info) ||
        !(directory ? S_ISDIR(info.stx_mode) : S_ISREG(info.stx_mode))) {
        return false;
    }
    if (id) {
        // Inode numbers can be reused immediately after removal.
        if (!(info.stx_mask & STATX_BTIME)) {
            return false;
        }
        snprintf(id, 80, "%x-%x-%llx-%llx-%x", info.stx_dev_major, info.stx_dev_minor,
                 (unsigned long long)info.stx_ino, (unsigned long long)info.stx_btime.tv_sec,
                 info.stx_btime.tv_nsec);
    }
    return true;
}

static bool absent(const char *path) {
    struct stat info;
    return lstat(path, &info) != 0 && errno == ENOENT;
}

static FILE *open_file(const char *path, bool write) {
    int fd = open(path, O_NOFOLLOW | O_CLOEXEC |
                  (write ? O_WRONLY | O_CREAT | O_EXCL : O_RDONLY | O_NONBLOCK), 0600);
    if (fd < 0) {
        return NULL;
    }
    FILE *file = fdopen(fd, write ? "wb" : "rb");
    if (!file) {
        close(fd);
    }
    return file;
}

static bool make_dir(const char *path) {
    return mkdir(path, 0700) == 0;
}

static bool publish(const char *from, const char *to, bool replace) {
    return renameat2(AT_FDCWD, from, AT_FDCWD, to, replace ? 0 : RENAME_NOREPLACE) == 0;
}

static void discard(const char *path, bool directory) {
    if (directory) {
        rmdir(path);
    } else {
        unlink(path);
    }
}

intptr_t files_lock(const char *dir, const folder *project) {
    char path[PATH_BYTES], name[96];
    snprintf(name, sizeof name, "%s.lock", project->id);
    if (!files_join(path, dir, name)) {
        return 0;
    }
    int fd = open(path, O_CREAT | O_RDWR | O_NOFOLLOW, 0600);
    if (fd < 0) {
        return 0;
    }
    if (fd <= STDERR_FILENO || flock(fd, LOCK_EX | LOCK_NB)) {
        close(fd);
        return 0;
    }
    return fd;
}

void files_unlock(intptr_t token) {
    close((int)token);
}

bool files_list(const folder *root, bool (*visit)(void *, const char *), void *context) {
    DIR *dir = opendir(root->path);
    if (!dir) {
        return false;
    }
    bool ok;
    for (;;) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (!entry) {
            ok = errno == 0;
            break;
        }
        if (!visit(context, entry->d_name)) {
            ok = false;
            break;
        }
    }
    closedir(dir);
    return ok;
}
#endif

bool files_join(char *out, const char *dir, const char *name) {
    const size_t n = strlen(dir);
    const int len = snprintf(out, PATH_BYTES, "%s%s%s", dir, n && dir[n-1] == SEP[0] ? "" : SEP, name);
    return len > 0 && len < PATH_BYTES;
}

bool files_supported(const char *path, size_t reserve) {
    // CMake list separators, generator expressions and line delimiters
    // cannot round-trip through project variables and the reload manifest.
    if (!absolute(path) || strpbrk(path, ";\r\n\"<>|") || reserve >= PATH_BYTES ||
        strlen(path) >= PATH_BYTES - reserve) {
        return false;
    }
    // CMake splits lists at semicolons only outside balanced brackets.
    int brackets = 0;
    for (const char *p = path; *p; ++p) {
        if (*p == '[') {
            ++brackets;
        } else if (*p == ']' && --brackets < 0) {
            return false;
        }
    }
    if (brackets) {
        return false;
    }
#ifdef _WIN32
    wchar_t w[PATH_BYTES];
    return !strchr(path + 2, ':') && !strchr(path, '/') && wide(path, w) &&
           wcslen(w) + reserve < MAX_PATH;
#else
    return !strchr(path, '\\') && g_utf8_validate(path, -1, NULL);
#endif
}

// Reject redirected parents as well as a link at the final component.
static bool walk(const char *path, bool create) {
    if (!absolute(path) || strlen(path) >= PATH_BYTES) {
        return false;
    }
    char copy[PATH_BYTES];
    strcpy(copy, path);
    char *part = strchr(copy, SEP[0]) + 1;
    while (*part) {
        char *end = strchr(part, SEP[0]);
        if (end) {
            *end = 0;
        }
        if (!*part || !strcmp(part, ".") || !strcmp(part, "..") ||
            (!identity(copy, true, NULL) && !(create && make_dir(copy)))) {
            return false;
        }
        if (!end) {
            break;
        }
        *end = SEP[0];
        part = end + 1;
    }
    return true;
}

bool files_ensure(const char *dir) {
    return walk(dir, true);
}

bool files_folder(folder *out, const char *path) {
    if (!files_supported(path, 0) || !walk(path, false) || !identity(path, true, out->id)) {
        return false;
    }
    strcpy(out->path, path);
    return true;
}

bool files_same(const folder *saved) {
    folder current;
    return files_folder(&current, saved->path) && !strcmp(current.id, saved->id);
}

bool files_source(const char *path) {
    char file[PATH_BYTES];
    return files_join(file, path, "CMakeLists.txt") && identity(file, false, NULL) &&
           files_join(file, path, "CMakeCache.txt") && absent(file) &&
           files_join(file, path, "CMakeFiles") && absent(file);
}

bool files_storage(char *settings, char *cache) {
#ifdef _WIN32
    char base[PATH_BYTES];
    const wchar_t *local = _wgetenv(L"LOCALAPPDATA");
    if (!local || !utf8(local, base) || !files_join(settings, base, "Olivia\\Launcher") ||
        !files_join(cache, settings, "build")) {
        return false;
    }
#else
    const char *config = getenv("XDG_CONFIG_HOME"), *data = getenv("XDG_CACHE_HOME");
    const char *home = getenv("HOME");
    char a[PATH_BYTES], b[PATH_BYTES];
    if (!config || !absolute(config)) {
        if (!home || !files_join(a, home, ".config")) {
            return false;
        }
        config = a;
    }
    if (!data || !absolute(data)) {
        if (!home || !files_join(b, home, ".cache")) {
            return false;
        }
        data = b;
    }
    if (!files_join(settings, config, "olivia") || !files_join(cache, data, "olivia")) {
        return false;
    }
#endif
    return files_supported(settings, 80) && files_supported(cache, BUILD_KEY_BYTES + BUILD_RESERVE) &&
           files_ensure(settings);
}

bool files_read(const char *dir, const char *name, char *text) {
    char path[PATH_BYTES];
    if (!files_join(path, dir, name) || !identity(path, false, NULL)) {
        return false;
    }
    FILE *file = open_file(path, false);
    if (!file) {
        return false;
    }
    size_t n = fread(text, 1, PATH_BYTES - 1, file);
    const bool ok = n && fgetc(file) == EOF && !ferror(file) && !memchr(text, 0, n);
    fclose(file);
    text[n] = 0;
    return ok;
}

static bool temporary(char *path, const char *dir, unsigned attempt) {
    char name[80];
#ifdef _WIN32
    unsigned long pid = GetCurrentProcessId();
#else
    unsigned long pid = (unsigned long)getpid();
#endif
    snprintf(name, sizeof name, STAGING "%lu-%u", pid, attempt);
    return files_join(path, dir, name);
}

bool files_write(const char *dir, const char *name, const char *text) {
    char path[PATH_BYTES], temp[PATH_BYTES];
    if (!files_join(path, dir, name)) {
        return false;
    }
    FILE *file = NULL;
    for (unsigned i = 0; i < 32 && !file && temporary(temp, dir, i); ++i) {
        file = open_file(temp, true);
    }
    if (!file) {
        return false;
    }
    const bool ok = fputs(text, file) >= 0;
    if (!fclose(file) && ok && publish(temp, path, true)) {
        return true;
    }
    discard(temp, false);
    return false;
}

bool files_build(const char *dir, const folder *source, const char *profile) {
    // The short cache key is only a locator. Never reuse a directory
    // without checking its origin, including the original path spelling.
    char key[256], saved[PATH_BYTES];
    int n = snprintf(key, sizeof key, "%s/%s", source->id, profile);
    if (n < 0 || (size_t)n >= sizeof key) {
        return false;
    }
    if (make_dir(dir)) {
        return files_write(dir, "olivia-source", source->path) && files_write(dir, "olivia-profile", key);
    }
    return walk(dir, false) && files_read(dir, "olivia-profile", saved) && !strcmp(key, saved) &&
           files_read(dir, "olivia-source", saved) && !strcmp(source->path, saved);
}

static bool copy(FILE *dst, const char *source, const char *name) {
    char path[PATH_BYTES];
    if (!files_join(path, source, name)) {
        return false;
    }
    FILE *src = open_file(path, false);
    if (!src) {
        return false;
    }
    char block[8192];
    size_t n;
    while ((n = fread(block, 1, sizeof block, src)) && fwrite(block, 1, n, dst) == n) {
    }
    const bool ok = !n && !ferror(src);
    fclose(src);
    return ok;
}

bool files_create(const folder *root, const char *source, const char *path, folder *result) {
    static const char *const names[] = {
        "CMakeLists.txt", "game.cmake", "game.c", "game.h", "test_game.c", "wasm.mjs", "olivia.project"
    };
    enum { count = sizeof names / sizeof *names };
    char temp[PATH_BYTES], file[PATH_BYTES], ids[count][80] = {0};
    if (!files_same(root) || !absent(path)) {
        return false;
    }
    bool created = false;
    for (unsigned i = 0; i < 32 && !created && temporary(temp, root->path, i); ++i) {
        created = make_dir(temp);
    }
    folder stage;
    if (!created || !files_folder(&stage, temp)) {
        return false;
    }
    size_t i = 0;
    for (; i < count; ++i) {
        if (!files_same(&stage) || !files_join(file, temp, names[i])) {
            break;
        }
        FILE *dst = open_file(file, true);
        if (!dst) {
            break;
        }
        const bool ok = i == count - 1 ? fputs("1\n", dst) >= 0 : copy(dst, source, names[i]);
        const bool closed = fclose(dst) == 0;
        if (!identity(file, false, ids[i]) || !ok || !closed) {
            break;
        }
    }
    if (i == count && files_same(root) && files_same(&stage) && publish(temp, path, false)) {
        return files_folder(result, path) && !strcmp(stage.id, result->id);
    }
    // Never recurse or remove the destination. Ignore anything we did not stage.
    for (i = 0; i < count; ++i) {
        char id[80];
        if (ids[i][0] && files_same(&stage) && files_join(file, temp, names[i]) &&
            identity(file, false, id) && !strcmp(id, ids[i])) {
            discard(file, false);
        }
    }
    if (files_same(&stage)) {
        discard(temp, true);
    }
    return false;
}
