#ifndef OLIVIA_LAUNCHER_NATIVE_H
#define OLIVIA_LAUNCHER_NATIVE_H

#include <stdbool.h>

enum { PATH_BYTES = 4096, ERROR_BYTES = 1024 };
typedef enum { DESKTOP_ERROR, DESKTOP_CANCEL, DESKTOP_OK } desktop_result;

// UI thread. Borrow the owner window and UTF-8 strings for the call.
// Caller supplies PATH_BYTES for a picked absolute path and ERROR_BYTES
// for diagnostics. Only DESKTOP_OK publishes a path or confirms a move.
desktop_result native_pick(void *owner, const char *title, char *path, char *error);
bool native_can_trash(const char *path);
desktop_result native_trash(void *owner, const char *path, char *error);

#endif
