#ifndef OLIVIA_SCENE_FILE_H
#define OLIVIA_SCENE_FILE_H

#include "scene.h"

// Borrow the UTF-8 project path or, when packaged, a bare ASCII filename beside
// the executable. Report the path and cause on failure and leave out intact.
[[nodiscard]] bool scene_file_load(scene *out, const char *path, const char *asset, bool packaged);

// Borrow a valid scene. Replace the project file only after closing a
// complete temporary sibling. Failure leaves the original file intact.
[[nodiscard]] bool scene_file_save(const scene *s, const char *path);

#endif
