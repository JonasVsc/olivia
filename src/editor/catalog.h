#ifndef OLIVIA_EDITOR_CATALOG_H
#define OLIVIA_EDITOR_CATALOG_H

#include <stdbool.h>
#include <stddef.h>

typedef enum asset_kind { ASSET_MESH, ASSET_SCENE, ASSET_BLEND, ASSET_GLB } asset_kind;

typedef struct catalog_item {
    asset_kind kind;
    // Absolute path and display label. Only registered meshes carry their
    // GLB source path and registration name. Never open a display label.
    const char *path, *label, *source, *name;
} catalog_item;

typedef struct catalog {
    catalog_item *items;
    size_t count, capacity;
} catalog;

// Zero-initialize once. Replaces the owned entries and all borrowed strings
// on each call. On failure the catalog is empty. Close after the last use.
[[nodiscard]] bool catalog_load(catalog *list, const char *manifest);
void catalog_close(catalog *list);

// Compare two catalog paths using the same rules as discovery.
bool catalog_same_path(const char *a, const char *b);

#endif
