#ifndef OLIVIA_RELOAD_H
#define OLIVIA_RELOAD_H

#include "olivia.h"
#include "ui.h"
#include "../mesh_file.h"
#include "../scene.h"

typedef struct module {
    void *handle;
    const olivia_api *api;
    const ui_provider *ui;
    char path[96];
} module;

typedef struct asset_update {
    mesh_file file;
    double prepare_ms;
} asset_update;

// Enter the configured build tree before calling and remain there for
// the process lifetime. The main thread owns returned modules. Release
// each only after its last callback returns.
// On success also return the initial live asset if configured, else null.
// Fill caller-owned model only if the project has a scene.
[[nodiscard]] module *reload_open(asset_update **initial_asset, scene *model);
// Borrow the project path until shutdown. Null for projects without a scene.
const char *reload_scene_path(void);
[[nodiscard]] module *reload_poll(void);
// Transfer ownership to the main thread, independently of module changes.
[[nodiscard]] asset_update *reload_poll_asset(void);
void reload_release_asset(asset_update *update);
const char *reload_asset_path(void);
// Return a replaced image to the worker after its last frame.
void reload_retire(module *image);
void reload_release(module *image);
void reload_stop(void);
#endif
