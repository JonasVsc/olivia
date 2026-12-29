#ifndef OLIVIA_PLATFORM_ASSET_H
#define OLIVIA_PLATFORM_ASSET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

// Reserve up to three UTF-8 bytes per Windows UTF-16 code unit.
enum { ASSET_PATH_CAPACITY = 4096, ASSET_PATH_BYTES = 3 * ASSET_PATH_CAPACITY };

#ifdef _WIN32
// Convert a UTF-8 project path into ASSET_PATH_CAPACITY caller-owned
// wide characters. On failure discard the output.
[[nodiscard]] bool asset_utf16(const char *path, wchar_t *out);
#endif

// Open a UTF-8 project path in binary read mode. The caller closes the
// returned stream. On failure return null and set errno.
[[nodiscard]] FILE *asset_read_path(const char *path);

// Open an ASCII filename beside the executable. Supply a separate
// ASSET_PATH_BYTES buffer for the diagnostic path. Close the returned
// binary stream after use. Failure prints a diagnostic and returns null.
[[nodiscard]] FILE *asset_open(const char *name, char *label);

#endif
