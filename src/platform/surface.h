#ifndef OLIVIA_SURFACE_H
#define OLIVIA_SURFACE_H

#include <vulkan/vulkan.h>

const char *platform_surface_extension(void);
// Destroy the surface before destroying its instance or window.
VkResult platform_create_surface(VkInstance instance, VkSurfaceKHR *surface);

#endif
