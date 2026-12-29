#ifndef OLIVIA_SCENE_FILE_H
#define OLIVIA_SCENE_FILE_H

#include "scene.h"

// Borrow the UTF-8 project path or, when packaged, a bare ASCII filename beside
// the executable. Pass a null asset to discover the validated scene's asset.
// Report the path and cause on failure and leave out intact.
[[nodiscard]] bool scene_file_load(scene *out, const char *path, const char *asset, bool packaged);

// Borrow a valid scene. Replace the project file only after closing a
// complete temporary sibling. Failure leaves the original file intact.
[[nodiscard]] bool scene_file_save(const scene *s, const char *path);

typedef enum { SCENE_FILE_OK, SCENE_FILE_CHANGED, SCENE_FILE_ERROR } scene_file_result;

// Borrow the last loaded or saved encoding. Compare under the exclusive
// sibling before replacing the file. A changed or deleted scene returns
// SCENE_FILE_CHANGED. Failures leave the destination and inputs intact.
[[nodiscard]] scene_file_result scene_file_save_checked(const scene *s, const char *path,
                                                        const unsigned char *saved, size_t saved_size);

#endif
