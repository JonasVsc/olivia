#ifndef VIEWER_HUD_H
#define VIEWER_HUD_H

#include <stdint.h>

// Use session storage in a module and the linked camera otherwise.
// Angles are in hundredths of a degree.
void viewer_angles(const void *storage, int32_t *azimuth, int32_t *elevation);
void viewer_reset(void *storage);

#endif
