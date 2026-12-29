#ifndef OLIVIA_EDITOR_BLENDER_H
#define OLIVIA_EDITOR_BLENDER_H

#include "catalog.h"

typedef struct blender_job blender_job;

// Start with a null job list. Borrow the catalog and optional unsaved scene
// path for this call. On failure return a static diagnostic and start no job.
[[nodiscard]] const char *blender_open(blender_job **jobs, const catalog *list,
                                       const catalog_item *item, const char *unsaved);
// Reap only our own children, without blocking. False reports a failed exit.
[[nodiscard]] bool blender_poll(blender_job **jobs);
// Release the editor's bookkeeping at exit. Leave Blender sessions running.
void blender_close(blender_job *jobs);

#endif
