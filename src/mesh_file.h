#ifndef OLIVIA_MESH_FILE_H
#define OLIVIA_MESH_FILE_H

#include "olivia.h"
#include <stdio.h>

// The mesh borrows both arrays from storage. Free storage after upload.
typedef struct mesh_file {
    olivia_mesh mesh;
    void *storage;
} mesh_file;

// Borrow a seekable binary stream positioned at the start. Return a static
// error and leave out unchanged on failure, or null and transfer ownership.
[[nodiscard]] const char *mesh_file_read(FILE *file, mesh_file *out);

// Read an ASCII filename beside the desktop executable. On failure report
// the path and cause and leave out unchanged. On success the caller owns it.
[[nodiscard]] bool mesh_file_load(const char *name, mesh_file *out);

#endif
