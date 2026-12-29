#ifndef OLIVIA_LAUNCHER_H
#define OLIVIA_LAUNCHER_H

#include "native.h"

#include <stddef.h>
#include <stdint.h>

typedef struct launcher launcher;
enum { LAUNCHER_LOG_BYTES = 32768 };
typedef enum { CHOOSE, EXISTING, CREATE, OPEN, TRASH, RETRY, REFRESH } action;

typedef struct launcher_view {
    const char *root, *path, *status, *log;
    size_t count, selected;
    bool busy, can_delete, retry;
} launcher_view;

// Single UI thread. Keep owner alive until stop. Poll while busy, including
// after hiding the window. Only stop when idle. Start can fail with NULL.
launcher *launcher_start(void *owner);
void launcher_stop(launcher *app);
bool launcher_tick(launcher *app);
void launcher_action(launcher *app, action command, const char *name);
void launcher_select(launcher *app, size_t index);

// Views and names are borrowed until the next mutation. SIZE_MAX means
// no selection. Destination writes a full path (PATH_BYTES) on success.
const launcher_view *launcher_read(const launcher *app);
const char *launcher_name(const launcher *app, size_t index);
bool launcher_destination(const launcher *app, const char *name, char *path);

bool ui_confirm(void *owner, const char *title, const char *message, bool danger);

#endif
