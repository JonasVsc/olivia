#ifndef OLIVIA_RELOAD_H
#define OLIVIA_RELOAD_H

#include "olivia.h"

typedef struct module {
    void *handle;
    const olivia_api *api;
    char path[96];
} module;

// Open one configured build tree for the process lifetime. The main thread
// owns returned modules. Release each only after its last callback returns.
[[nodiscard]] module *reload_open(const char *directory);
[[nodiscard]] module *reload_poll(void);
// Return a replaced image to the worker after its last frame.
void reload_retire(module *image);
void reload_release(module *image);
void reload_stop(void);
#endif
