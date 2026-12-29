#ifndef OLIVIA_EDITOR_BROWSER_H
#define OLIVIA_EDITOR_BROWSER_H

#include "catalog.h"
#include "../platform/platform.h"
#include "../ui/core.h"

enum { BROWSER_SELECT = 1, BROWSER_PREV, BROWSER_NEXT };

typedef struct browser {
    ui_context ui;
    const catalog_item *selected;
    size_t first;
    bool activated;
    const char *error, *subject;
} browser;

// Zero-initialize once. Reset on open, catalog replacement and return from
// Play. Keep the catalog and its strings unchanged until reset. A null list
// reports a read failure. Selection borrows an item until reset and activated
// marks only the frame of a row press or Enter. Borrow output until the next
// call. Zero extent produces no output.
const ui_output *browser_update(browser *b, const catalog *list, viewport_input input,
                                uint32_t width, uint32_t height, bool reset);

// Borrow a subject (a label or hint) and diagnostic until reset or dismissal.
const ui_output *browser_error(browser *b, const char *subject, const char *message);

#endif
