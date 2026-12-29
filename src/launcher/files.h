#ifndef OLIVIA_LAUNCHER_FILES_H
#define OLIVIA_LAUNCHER_FILES_H

#include "native.h"

#include <stddef.h>
#include <stdint.h>

#ifdef _WIN32
#define SEP "\\"
#else
#define SEP "/"
#endif

// A separator and 16 hex digits, then room for generated MSBuild paths.
enum { BUILD_KEY_BYTES = 17, BUILD_RESERVE = 96 };

typedef struct folder {
    char path[PATH_BYTES];
    char id[80];
} folder;

// Absolute native UTF-8 paths only. Path outputs hold PATH_BYTES, with no
// truncation on success. Borrow all arguments for the duration of the call.
bool files_storage(char *settings, char *cache);
bool files_join(char *out, const char *dir, const char *name);
bool files_supported(const char *path, size_t reserve);
bool files_folder(folder *out, const char *path);
bool files_same(const folder *saved);
bool files_source(const char *path);
bool files_list(const folder *root, bool (*visit)(void *, const char *), void *context);
bool files_create(const folder *root, const char *source, const char *path, folder *result);
bool files_ensure(const char *dir);
bool files_build(const char *dir, const folder *source, const char *profile);

// Settings are short, plain UTF-8 files. Write by atomic replacement.
bool files_read(const char *dir, const char *name, char *text);
bool files_write(const char *dir, const char *name, const char *text);

// A successful lock returns a positive token. Release exactly once.
// The current child inherits the same open file description.
intptr_t files_lock(const char *dir, const folder *project);
void files_unlock(intptr_t token);

#endif
