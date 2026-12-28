#ifndef OLIVIA_PLATFORM_ASSET_H
#define OLIVIA_PLATFORM_ASSET_H

#include <stdio.h>

// Reserve up to three UTF-8 bytes per Windows UTF-16 code unit.
enum { ASSET_PATH_CAPACITY = 4096, ASSET_PATH_BYTES = 3 * ASSET_PATH_CAPACITY };

// Open an ASCII filename beside the executable. Supply a separate
// ASSET_PATH_BYTES buffer for the diagnostic path. Close the returned
// binary stream after use. Failure prints a diagnostic and returns null.
[[nodiscard]] FILE *asset_open(const char *name, char *label);

#endif
