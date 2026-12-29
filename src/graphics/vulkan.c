#include "graphics.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

#include "../platform/platform.h"
#include "../platform/surface.h"
#include "../ui/font.h"
#include "ui_spv.h"
#include "mesh_spv.h"
#include "pbr_spv.h"
#include "triangle_spv.h"

enum { FRAME_COUNT = 2 };

typedef struct buffer {
    VkBuffer handle;
    VkDeviceMemory memory;
} buffer;

typedef struct image {
    VkImage handle;
    VkDeviceMemory memory;
    VkImageView view;
} image;

typedef struct draw {
    VkDescriptorSet textures;
    uint32_t first_index, index_count;
    float material[8];
} draw;

typedef struct mesh_resources {
    buffer geometry, staging;
    VkDeviceSize normal_offset, index_offset;
    uint32_t index_count;
    VkDescriptorPool descriptors;
    image *textures;
    uint32_t texture_count;
    draw *draws;
    uint32_t draw_count;
} mesh_resources;

typedef struct frame {
    VkCommandBuffer commands;
    VkFence done;
    VkSemaphore acquired;
    image depth;
    buffer instances;
    void *mapped;
    const ui_output *source;
    uint32_t generation;
} frame;

typedef struct target {
    VkImageView view;
    // Presentation can outlive the submission fence. Reuse this semaphore
    // only after acquiring its image again.
    VkSemaphore rendered;
} target;

static struct renderer {
    VkInstance instance;
    VkSurfaceKHR surface;
    VkPhysicalDevice physical;
    VkDevice device;
    VkQueue queue;
    VkCommandPool pool;
    frame frames[FRAME_COUNT];
    uint32_t next_frame;
    VkPipelineLayout layout;
    VkPipeline pipeline;
    VkShaderStageFlags stages;
    uint32_t transform_bytes;
    mesh_resources asset, unfinished, font;
    VkPipelineLayout ui_layout;
    VkPipeline ui_pipeline;
    VkDescriptorSetLayout ui_textures;
    VkDescriptorSet atlas;
    VkSampler sampler;
    VkDescriptorSetLayout texture_layout;
    VkFormat depth_format;
    VkFormat format;
    VkSwapchainKHR swapchain;
    VkExtent2D extent;
    uint32_t image_count;
    VkImage *images;
    target *targets;
    image preview;
    buffer readback;
    bool presented;
} gpu;

#ifdef OLIVIA_BENCHMARK
double graphics_wait_s;
#endif

static bool success(VkResult result, const char *operation) {
    if (result != VK_SUCCESS) {
        fprintf(stderr, "Vulkan: %s failed (%d)\n", operation, (int)result);
        return false;
    }
    return true;
}

// Keep failed creation outputs out of the partial shutdown path.
#define CREATE(handle, fn, ...) do {                                      \
    if (!success(fn(__VA_ARGS__, NULL, &(handle)), #fn)) {                 \
        (handle) = VK_NULL_HANDLE;                                        \
        return false;                                                     \
    }                                                                     \
} while (0)

static bool create_instance(bool windowed) {
    const VkApplicationInfo app = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "Olivia",
        .apiVersion = VK_API_VERSION_1_3,
    };
    const char *extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, platform_surface_extension()};
    const VkInstanceCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &app,
        .enabledExtensionCount = windowed ? 2 : 0,
        .ppEnabledExtensionNames = windowed ? extensions : NULL,
    };
    CREATE(gpu.instance, vkCreateInstance, &info);
    if (!windowed) {
        return true;
    }
    VkSurfaceKHR surface;
    if (!success(platform_create_surface(gpu.instance, &surface), "create surface")) {
        return false;
    }
    gpu.surface = surface;
    return true;
}

static bool find_queue(VkPhysicalDevice device, uint32_t *family) {
    uint32_t count;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &count, NULL);
    VkQueueFamilyProperties *queues = calloc(count, sizeof(*queues));
    if (!queues) {
        return false;
    }
    vkGetPhysicalDeviceQueueFamilyProperties(device, &count, queues);
    uint32_t index = 0;
    for (; index < count; ++index) {
        VkBool32 present;
        if (!(queues[index].queueFlags & VK_QUEUE_GRAPHICS_BIT)) {
            continue;
        }
        if (!gpu.surface ||
            (vkGetPhysicalDeviceSurfaceSupportKHR(device, index, gpu.surface, &present) == VK_SUCCESS &&
             present)) {
            break;
        }
    }
    free(queues);
    *family = index;
    return index < count;
}

static bool choose_format(VkPhysicalDevice device) {
    if (!gpu.surface) {
        gpu.format = VK_FORMAT_R8G8B8A8_UNORM;
        VkFormatProperties properties;
        vkGetPhysicalDeviceFormatProperties(device, gpu.format, &properties);
        const VkFormatFeatureFlags required = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT |
                                              VK_FORMAT_FEATURE_TRANSFER_SRC_BIT;
        return (properties.optimalTilingFeatures & required) == required;
    }
    uint32_t count;
    if (vkGetPhysicalDeviceSurfaceFormatsKHR(device, gpu.surface, &count, NULL) != VK_SUCCESS) {
        return false;
    }
    VkSurfaceFormatKHR *formats = calloc(count, sizeof(*formats));
    if (!formats) {
        return false;
    }
    if (vkGetPhysicalDeviceSurfaceFormatsKHR(device, gpu.surface, &count, formats) == VK_SUCCESS) {
        for (uint32_t i = 0; i < count; ++i) {
            VkFormat format = formats[i].format;
            if (formats[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR &&
                (format == VK_FORMAT_B8G8R8A8_UNORM || format == VK_FORMAT_R8G8B8A8_UNORM)) {
                gpu.format = format;
                break;
            }
        }
    }
    free(formats);
    return gpu.format != VK_FORMAT_UNDEFINED;
}

static bool choose_depth_format(VkPhysicalDevice physical) {
    const VkFormat formats[] = {VK_FORMAT_D32_SFLOAT, VK_FORMAT_D16_UNORM};
    for (size_t i = 0; i < sizeof formats / sizeof *formats; ++i) {
        VkFormatProperties properties;
        vkGetPhysicalDeviceFormatProperties(physical, formats[i], &properties);
        if (properties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
            gpu.depth_format = formats[i];
            return true;
        }
    }
    return false;
}

static bool open_device(VkPhysicalDevice physical, uint32_t *family) {
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(physical, &properties);
    if (properties.apiVersion < VK_API_VERSION_1_3 || !find_queue(physical, family) ||
        (gpu.asset.index_count && !choose_depth_format(physical)) || !choose_format(physical)) {
        return false;
    }
    const float priority = 1.0f;
    const VkDeviceQueueCreateInfo queue = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = *family,
        .queueCount = 1,
        .pQueuePriorities = &priority,
    };
    // Both features are required by Vulkan 1.3. vkCreateDevice verifies them
    // along with swapchain support for windowed rendering.
    const VkPhysicalDeviceVulkan13Features features = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
        .dynamicRendering = VK_TRUE,
        .synchronization2 = VK_TRUE,
    };
    const char *extension = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    const VkDeviceCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = &features,
        .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &queue,
        .enabledExtensionCount = gpu.surface ? 1 : 0,
        .ppEnabledExtensionNames = gpu.surface ? &extension : NULL,
    };
    VkDevice device;
    if (!success(vkCreateDevice(physical, &info, NULL, &device), "vkCreateDevice")) {
        gpu.format = VK_FORMAT_UNDEFINED;
        return false;
    }
    gpu.physical = physical;
    gpu.device = device;
    vkGetDeviceQueue(device, *family, 0, &gpu.queue);
    if (!gpu.surface) {
        fprintf(stderr, "Vulkan preview adapter: %s\n", properties.deviceName);
    }
    return true;
}

static bool select_device(uint32_t *family) {
    uint32_t count;
    if (!success(vkEnumeratePhysicalDevices(gpu.instance, &count, NULL), "enumerate adapters")) {
        return false;
    }
    VkPhysicalDevice *devices = calloc(count, sizeof(*devices));
    if (!devices) {
        return false;
    }
    if (success(vkEnumeratePhysicalDevices(gpu.instance, &count, devices), "enumerate adapters")) {
        for (uint32_t i = 0; i < count; ++i) {
            if (open_device(devices[i], family)) {
                break;
            }
        }
    }
    free(devices);
    if (!gpu.device) {
        fputs(gpu.surface ?
              "Olivia needs Vulkan 1.3 with dynamic rendering, a graphics/present queue "
              "and an RGBA8 or BGRA8 UNORM swapchain.\n" :
              "Olivia preview needs Vulkan 1.3 with dynamic rendering, a graphics queue "
              "and an RGBA8 UNORM color attachment with transfer support.\n", stderr);
        return false;
    }
    return true;
}

static const VkSemaphoreCreateInfo semaphore_info = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};

static bool create_frames(uint32_t family) {
    const VkCommandPoolCreateInfo pool = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
        .queueFamilyIndex = family,
    };
    CREATE(gpu.pool, vkCreateCommandPool, gpu.device, &pool);
    const VkCommandBufferAllocateInfo allocate = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = gpu.pool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = gpu.surface ? FRAME_COUNT : 1,
    };
    VkCommandBuffer buffers[FRAME_COUNT];
    if (!success(vkAllocateCommandBuffers(gpu.device, &allocate, buffers), "allocate commands")) {
        return false;
    }
    const VkFenceCreateInfo fence = {
        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
        .flags = VK_FENCE_CREATE_SIGNALED_BIT,
    };
    for (uint32_t i = 0; i < allocate.commandBufferCount; ++i) {
        gpu.frames[i].commands = buffers[i];
        CREATE(gpu.frames[i].done, vkCreateFence, gpu.device, &fence);
        if (gpu.surface) {
            CREATE(gpu.frames[i].acquired, vkCreateSemaphore, gpu.device, &semaphore_info);
        }
    }
    return true;
}

static bool allocate_memory(VkMemoryRequirements requirements, VkMemoryPropertyFlags flags,
                            bool prefer_cached, VkDeviceMemory *memory) {
    VkPhysicalDeviceMemoryProperties properties;
    vkGetPhysicalDeviceMemoryProperties(gpu.physical, &properties);
    uint32_t index = UINT32_MAX;
    for (uint32_t i = 0; i < properties.memoryTypeCount; ++i) {
        const VkMemoryPropertyFlags available = properties.memoryTypes[i].propertyFlags;
        if (!(requirements.memoryTypeBits & (1u << i)) || (available & flags) != flags) {
            continue;
        }
        if (index == UINT32_MAX) {
            index = i;
        }
        if (!prefer_cached || (available & VK_MEMORY_PROPERTY_HOST_CACHED_BIT)) {
            index = i;
            break;
        }
    }
    if (index == UINT32_MAX) {
        fputs("Vulkan: no compatible memory type.\n", stderr);
        return false;
    }
    const VkMemoryAllocateInfo info = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = requirements.size,
        .memoryTypeIndex = index,
    };
    CREATE(*memory, vkAllocateMemory, gpu.device, &info);
    return true;
}

static void destroy_buffer(buffer *b) {
    vkDestroyBuffer(gpu.device, b->handle, NULL);
    vkFreeMemory(gpu.device, b->memory, NULL);
    *b = (buffer){0};
}

static bool map_buffer(buffer *b, VkDeviceSize bytes, VkBufferUsageFlags usage, void **data) {
    const VkBufferCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = bytes,
        .usage = usage,
    };
    CREATE(b->handle, vkCreateBuffer, gpu.device, &info);
    VkMemoryRequirements requirements;
    vkGetBufferMemoryRequirements(gpu.device, b->handle, &requirements);
    const VkMemoryPropertyFlags flags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                        VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    // Write-combined upload memory can make a CPU readback very slow.
    const bool readback = usage == VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    return allocate_memory(requirements, flags, readback, &b->memory) &&
           success(vkBindBufferMemory(gpu.device, b->handle, b->memory, 0), "bind buffer") &&
           success(vkMapMemory(gpu.device, b->memory, 0, bytes, 0, data), "map buffer");
}

static bool upload_mesh(mesh_resources *asset, const olivia_mesh *mesh, const olivia_pbr *surface) {
    // Pack xyz, optional normal/UV and indices in one immutable allocation.
    asset->normal_offset = (VkDeviceSize)mesh->vertex_count * 3 * sizeof(float);
    const size_t attributes = surface ? mesh->vertex_count * 5 * sizeof(float) : 0;
    asset->index_offset = asset->normal_offset + attributes;
    const VkDeviceSize index_bytes = (VkDeviceSize)mesh->index_count * sizeof(uint16_t);
    if (asset->index_offset + index_bytes > SIZE_MAX) {
        return false;
    }
    void *data;
    if (!map_buffer(&asset->geometry, asset->index_offset + index_bytes,
                    VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT, &data)) {
        return false;
    }
    memcpy(data, mesh->positions, (size_t)asset->normal_offset);
    if (surface) {
        memcpy((char *)data + asset->normal_offset, surface->normal_uv, attributes);
    }
    memcpy((char *)data + asset->index_offset, mesh->indices, (size_t)index_bytes);
    vkUnmapMemory(gpu.device, asset->geometry.memory);
    return true;
}

static bool create_pipeline(bool ui) {
    const bool indexed = !ui && gpu.asset.index_count != 0;
    const bool pbr = !ui && gpu.asset.draw_count != 0;
    const VkPushConstantRange constants = {
        .stageFlags = ui ? VK_SHADER_STAGE_VERTEX_BIT : gpu.stages,
        .size = ui ? 16 : gpu.transform_bytes + (pbr ? sizeof(gpu.asset.draws->material) : 0),
    };
    const VkPipelineLayoutCreateInfo layout = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = ui || pbr,
        .pSetLayouts = ui ? &gpu.ui_textures : &gpu.texture_layout,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &constants,
    };
    VkPipelineLayout *pipeline_layout = ui ? &gpu.ui_layout : &gpu.layout;
    CREATE(*pipeline_layout, vkCreatePipelineLayout, gpu.device, &layout);
    const VkShaderModuleCreateInfo module = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = ui ? sizeof(ui_spv) : pbr ? sizeof(pbr_spv) : indexed ? sizeof(mesh_spv) : sizeof(triangle_spv),
        .pCode = ui ? ui_spv : pbr ? pbr_spv : indexed ? mesh_spv : triangle_spv,
    };
    VkShaderModule shader;
    CREATE(shader, vkCreateShaderModule, gpu.device, &module);
    const VkPipelineShaderStageCreateInfo stages[] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
         .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = shader, .pName = "vertexMain"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
         .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = shader, .pName = "fragmentMain"},
    };
    const VkPipelineRenderingCreateInfo rendering = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .colorAttachmentCount = 1,
        .pColorAttachmentFormats = &gpu.format,
        .depthAttachmentFormat = gpu.depth_format,
    };
    const VkDynamicState states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    const VkPipelineColorBlendAttachmentState attachment = {
        .blendEnable = ui,
        .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
        .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
        .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                          VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
    };
    const VkVertexInputBindingDescription bindings[] = {
        {0, 3 * sizeof(float), VK_VERTEX_INPUT_RATE_VERTEX},
        {1, 5 * sizeof(float), VK_VERTEX_INPUT_RATE_VERTEX},
    };
    const VkVertexInputAttributeDescription attributes[] = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0},
        {1, 1, VK_FORMAT_R32G32B32_SFLOAT, 0},
        {2, 1, VK_FORMAT_R32G32_SFLOAT, 3 * sizeof(float)},
    };
    const VkVertexInputBindingDescription instances = {0, sizeof(ui_quad), VK_VERTEX_INPUT_RATE_INSTANCE};
    const VkVertexInputAttributeDescription fields[] = {
        {0, 0, VK_FORMAT_R32G32B32A32_SINT, 0},
        {1, 0, VK_FORMAT_R32G32_UINT, offsetof(ui_quad, color)},
    };
    const VkGraphicsPipelineCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = &rendering,
        .stageCount = 2,
        .pStages = stages,
        .pVertexInputState = &(VkPipelineVertexInputStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
            .vertexBindingDescriptionCount = ui ? 1 : pbr ? 2 : indexed,
            .pVertexBindingDescriptions = ui ? &instances : bindings,
            .vertexAttributeDescriptionCount = ui ? 2 : pbr ? 3 : indexed,
            .pVertexAttributeDescriptions = ui ? fields : attributes,
        },
        .pInputAssemblyState = &(VkPipelineInputAssemblyStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
            .topology = ui ? VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
        },
        .pViewportState = &(VkPipelineViewportStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
            .viewportCount = 1, .scissorCount = 1,
        },
        .pRasterizationState = &(VkPipelineRasterizationStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
            .cullMode = pbr ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE,
            .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
            .lineWidth = 1.0f,
        },
        .pMultisampleState = &(VkPipelineMultisampleStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
            .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
        },
        .pDepthStencilState = &(VkPipelineDepthStencilStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
            .depthTestEnable = indexed,
            .depthWriteEnable = indexed,
            .depthCompareOp = VK_COMPARE_OP_LESS,
        },
        .pColorBlendState = &(VkPipelineColorBlendStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
            .attachmentCount = 1, .pAttachments = &attachment,
        },
        .pDynamicState = &(VkPipelineDynamicStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
            .dynamicStateCount = 2, .pDynamicStates = states,
        },
        .layout = *pipeline_layout,
    };
    VkResult result = vkCreateGraphicsPipelines(gpu.device, VK_NULL_HANDLE, 1, &info, NULL,
                                                ui ? &gpu.ui_pipeline : &gpu.pipeline);
    vkDestroyShaderModule(gpu.device, shader, NULL);
    return success(result, "create graphics pipeline");
}

static void destroy_image(image *img) {
    vkDestroyImageView(gpu.device, img->view, NULL);
    vkDestroyImage(gpu.device, img->handle, NULL);
    vkFreeMemory(gpu.device, img->memory, NULL);
    *img = (image){0};
}

static void destroy_swapchain(void) {
    for (uint32_t i = 0; i < FRAME_COUNT; ++i) {
        destroy_image(&gpu.frames[i].depth);
    }
    for (uint32_t i = 0; i < gpu.image_count; ++i) {
        vkDestroyImageView(gpu.device, gpu.targets[i].view, NULL);
        vkDestroySemaphore(gpu.device, gpu.targets[i].rendered, NULL);
    }
    free(gpu.images);
    free(gpu.targets);
    gpu.images = NULL;
    gpu.targets = NULL;
    gpu.image_count = 0;
    vkDestroySwapchainKHR(gpu.device, gpu.swapchain, NULL);
    gpu.swapchain = VK_NULL_HANDLE;
}

static const VkImageSubresourceRange color = {
    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1,
};

static const VkImageSubresourceRange depth = {
    .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT, .levelCount = 1, .layerCount = 1,
};

static bool create_image(image *img, VkFormat format, VkExtent2D extent, uint32_t levels,
                         VkImageUsageFlags usage, VkImageAspectFlags aspect) {
    const VkImageCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = format,
        .extent = {extent.width, extent.height, 1},
        .mipLevels = levels,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = usage,
    };
    CREATE(img->handle, vkCreateImage, gpu.device, &info);
    VkMemoryRequirements requirements;
    vkGetImageMemoryRequirements(gpu.device, img->handle, &requirements);
    if (!allocate_memory(requirements, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, false, &img->memory) ||
        !success(vkBindImageMemory(gpu.device, img->handle, img->memory, 0), "bind image")) {
        return false;
    }
    const VkImageViewCreateInfo view = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = img->handle,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = format,
        .subresourceRange = {.aspectMask = aspect, .levelCount = levels, .layerCount = 1},
    };
    CREATE(img->view, vkCreateImageView, gpu.device, &view);
    return true;
}

static void copy_texture(VkCommandBuffer cmd, VkBuffer staging, VkDeviceSize offset,
                         VkImage dst, const olivia_texture *src) {
    VkImageMemoryBarrier2 barrier = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .dstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
        .dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
        .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = dst,
        .subresourceRange = {
            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = src->levels, .layerCount = 1,
        },
    };
    const VkDependencyInfo dependency = {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = &barrier,
    };
    vkCmdPipelineBarrier2(cmd, &dependency);
    uint32_t w = src->width, h = src->height;
    for (uint32_t level = 0; level < src->levels; ++level) {
        const VkBufferImageCopy copy = {
            .bufferOffset = offset,
            .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, level, 0, 1},
            .imageExtent = {w, h, 1},
        };
        vkCmdCopyBufferToImage(cmd, staging, dst, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
        offset += w * h * 4;
        w = w > 1 ? w / 2 : 1;
        h = h > 1 ? h / 2 : 1;
    }
    barrier.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT;
    barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    barrier.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    barrier.dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
    barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    vkCmdPipelineBarrier2(cmd, &dependency);
}

static bool upload_textures(mesh_resources *asset, const olivia_pbr *surface) {
    // The last image supplies missing maps. White works in either color space.
    const uint8_t pixel[] = {255, 255, 255, 255};
    const olivia_texture white = {
        .width = 1, .height = 1, .levels = 1, .size_bytes = sizeof pixel, .pixels = pixel,
    };
    const bool font = asset == &gpu.font;
    const uint32_t count = surface->texture_count + !font;
    asset->textures = calloc(count, sizeof(*asset->textures));
    if (!asset->textures) {
        return false;
    }
    asset->texture_count = count;
    size_t bytes = 0;
    for (uint32_t i = 0; i < asset->texture_count; ++i) {
        const olivia_texture *src = i < surface->texture_count ? &surface->textures[i] : &white;
        const VkFormat format = font ? VK_FORMAT_R32_UINT :
                                src->srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM;
        const VkExtent2D extent = {src->width, src->height};
        if (!create_image(&asset->textures[i], format, extent, src->levels,
                          VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                          VK_IMAGE_ASPECT_COLOR_BIT)) {
            return false;
        }
        bytes += src->size_bytes;
    }

    // Slot zero is idle at startup and after waiting for both frame fences.
    // Finish allocation before recording so a failed map leaves the slot usable.
    const VkCommandBuffer cmd = gpu.frames[0].commands;
    const VkCommandBufferBeginInfo begin = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };
    void *data;
    if (!map_buffer(&asset->staging, bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, &data)) {
        return false;
    }
    if (!success(vkBeginCommandBuffer(cmd, &begin), "begin upload")) {
        vkUnmapMemory(gpu.device, asset->staging.memory);
        return false;
    }
    size_t offset = 0;
    for (uint32_t i = 0; i < asset->texture_count; ++i) {
        const olivia_texture *src = i < surface->texture_count ? &surface->textures[i] : &white;
        memcpy((char *)data + offset, src->pixels, src->size_bytes);
        copy_texture(cmd, asset->staging.handle, offset, asset->textures[i].handle, src);
        offset += src->size_bytes;
    }
    vkUnmapMemory(gpu.device, asset->staging.memory);
    const VkSubmitInfo submit = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .commandBufferCount = 1,
        .pCommandBuffers = &cmd,
    };
    if (!success(vkEndCommandBuffer(cmd), "end upload") ||
        !success(vkQueueSubmit(gpu.queue, 1, &submit, VK_NULL_HANDLE), "submit upload")) {
        return false;
    }
    if (!success(vkQueueWaitIdle(gpu.queue), "wait for upload")) {
        if (!success(vkDeviceWaitIdle(gpu.device), "drain failed upload")) {
            // The copy may still own slot zero and all its resources. Retain
            // them until shutdown and prevent the next draw from reusing it.
            gpu.unfinished = *asset;
            *asset = (mesh_resources){0};
        }
        return false;
    }
    destroy_buffer(&asset->staging);
    return true;
}

static VkDescriptorImageInfo texture_info(const mesh_resources *asset, uint32_t index) {
    const uint32_t i = index == UINT32_MAX ? asset->texture_count - 1 : index;
    return (VkDescriptorImageInfo){
        .imageView = asset->textures[i].view,
        .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    };
}

static bool create_texture_layout(void) {
    const VkSamplerCreateInfo sampler = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT,
        .maxLod = VK_LOD_CLAMP_NONE,
    };
    CREATE(gpu.sampler, vkCreateSampler, gpu.device, &sampler);
    const VkDescriptorSetLayoutBinding bindings[] = {
        {2, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL},
        {3, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL},
        {4, VK_DESCRIPTOR_TYPE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, &gpu.sampler},
    };
    const VkDescriptorSetLayoutCreateInfo layout = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 3,
        .pBindings = bindings,
    };
    CREATE(gpu.texture_layout, vkCreateDescriptorSetLayout, gpu.device, &layout);
    return true;
}

static bool create_draws(mesh_resources *asset, const olivia_pbr *surface) {
    const VkDescriptorPoolSize sizes[] = {
        {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 2 * asset->draw_count},
        {VK_DESCRIPTOR_TYPE_SAMPLER, asset->draw_count},
    };
    const VkDescriptorPoolCreateInfo pool = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = asset->draw_count,
        .poolSizeCount = 2,
        .pPoolSizes = sizes,
    };
    CREATE(asset->descriptors, vkCreateDescriptorPool, gpu.device, &pool);
    const VkDescriptorSetAllocateInfo allocate = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = asset->descriptors,
        .descriptorSetCount = 1,
        .pSetLayouts = &gpu.texture_layout,
    };
    asset->draws = calloc(asset->draw_count, sizeof(*asset->draws));
    if (!asset->draws) {
        return false;
    }
    for (uint32_t i = 0; i < asset->draw_count; ++i) {
        const olivia_draw *src = &surface->draws[i];
        draw *dst = &asset->draws[i];
        dst->first_index = src->first_index;
        dst->index_count = src->index_count;
        memcpy(dst->material, src->base_color, sizeof src->base_color);
        dst->material[4] = src->metallic;
        dst->material[5] = src->roughness;
        if (!success(vkAllocateDescriptorSets(gpu.device, &allocate, &dst->textures), "allocate set")) {
            return false;
        }
        // Consecutive bindings 2 and 3 share descriptor type and stage flags.
        const VkDescriptorImageInfo images[] = {
            texture_info(asset, src->base_texture), texture_info(asset, src->mr_texture),
        };
        const VkWriteDescriptorSet write = {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = dst->textures,
            .dstBinding = 2,
            .descriptorCount = 2,
            .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
            .pImageInfo = images,
        };
        vkUpdateDescriptorSets(gpu.device, 1, &write, 0, NULL);
    }
    return true;
}

static bool upload_asset(mesh_resources *asset, const olivia_mesh *mesh, const olivia_pbr *surface) {
    asset->index_count = mesh->index_count;
    asset->draw_count = surface ? surface->draw_count : 0;
    return upload_mesh(asset, mesh, surface) &&
           (!surface || (upload_textures(asset, surface) && create_draws(asset, surface)));
}

static void destroy_asset(mesh_resources *asset) {
    destroy_buffer(&asset->geometry);
    destroy_buffer(&asset->staging);
    vkDestroyDescriptorPool(gpu.device, asset->descriptors, NULL);
    for (uint32_t i = 0; i < asset->texture_count; ++i) {
        destroy_image(&asset->textures[i]);
    }
    free(asset->textures);
    free(asset->draws);
}

static bool create_depth(frame *slot) {
    return create_image(&slot->depth, gpu.depth_format, gpu.extent, 1,
                        VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);
}

static bool create_swapchain(void) {
    VkSurfaceCapabilitiesKHR caps;
    if (!success(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu.physical, gpu.surface, &caps),
                 "query surface")) {
        return false;
    }
    gpu.extent = caps.currentExtent;
    if (gpu.extent.width == UINT32_MAX) {
        gpu.extent = (VkExtent2D){platform_width(), platform_height()};
    }
    if (!gpu.extent.width || !gpu.extent.height) {
        return true; // Minimized between event processing and surface query.
    }
    if (gpu.swapchain) {
        if (!success(vkDeviceWaitIdle(gpu.device), "wait for resize")) {
            return false;
        }
        destroy_swapchain();
    }
    uint32_t count = caps.minImageCount + 1;
    if (caps.maxImageCount && count > caps.maxImageCount) {
        count = caps.maxImageCount;
    }
    // Every pixel has alpha 1. Pick the lowest supported bit, preferring opaque.
    const VkCompositeAlphaFlagsKHR alpha = caps.supportedCompositeAlpha;
    const VkSwapchainCreateInfoKHR info = {
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = gpu.surface,
        .minImageCount = count,
        .imageFormat = gpu.format,
        .imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR,
        .imageExtent = gpu.extent,
        .imageArrayLayers = 1,
        .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .preTransform = caps.currentTransform,
        .compositeAlpha = (VkCompositeAlphaFlagBitsKHR)(alpha & (0u - alpha)),
        .presentMode = VK_PRESENT_MODE_FIFO_KHR,
        .clipped = VK_TRUE,
    };
    CREATE(gpu.swapchain, vkCreateSwapchainKHR, gpu.device, &info);
    if (!success(vkGetSwapchainImagesKHR(gpu.device, gpu.swapchain, &count, NULL), "count images")) {
        return false;
    }
    gpu.images = calloc(count, sizeof(*gpu.images));
    gpu.targets = calloc(count, sizeof(*gpu.targets));
    if (!gpu.images || !gpu.targets ||
        !success(vkGetSwapchainImagesKHR(gpu.device, gpu.swapchain, &count, gpu.images), "get images")) {
        return false;
    }
    gpu.image_count = count;
    for (uint32_t i = 0; i < count; ++i) {
        const VkImageViewCreateInfo view = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = gpu.images[i],
            .viewType = VK_IMAGE_VIEW_TYPE_2D,
            .format = gpu.format,
            .subresourceRange = color,
        };
        CREATE(gpu.targets[i].view, vkCreateImageView, gpu.device, &view);
        CREATE(gpu.targets[i].rendered, vkCreateSemaphore, gpu.device, &semaphore_info);
    }
    if (gpu.asset.index_count) {
        for (uint32_t i = 0; i < FRAME_COUNT; ++i) {
            if (!create_depth(&gpu.frames[i])) {
                return false;
            }
        }
    }
    return true;
}

static bool init_renderer(const olivia_mesh *mesh, const olivia_pbr *surface, bool windowed) {
    uint32_t family;
    gpu.asset.index_count = mesh ? mesh->index_count : 0;
    gpu.stages = VK_SHADER_STAGE_VERTEX_BIT | (surface ? VK_SHADER_STAGE_FRAGMENT_BIT : 0);
    gpu.transform_bytes = (surface ? 20 : mesh ? 16 : 4) * sizeof(float);
    return create_instance(windowed) && select_device(&family) && create_frames(family) &&
           (!surface || create_texture_layout()) &&
           (!mesh || upload_asset(&gpu.asset, mesh, surface)) && create_pipeline(false);
}

bool graphics_init(const olivia_mesh *mesh, const olivia_pbr *surface) {
    if (!init_renderer(mesh, surface, true) || !create_swapchain()) {
        graphics_shutdown();
        return false;
    }
    return true;
}

bool graphics_ui_init(void) {
    const olivia_texture texture = {
        .width = 8, .height = 128, .levels = 1,
        .size_bytes = sizeof ui_font, .pixels = (const uint8_t *)ui_font,
    };
    const olivia_pbr source = {.textures = &texture, .texture_count = 1};
    if (!upload_textures(&gpu.font, &source)) {
        return false;
    }
    const VkDescriptorSetLayoutBinding binding = {
        1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL,
    };
    const VkDescriptorSetLayoutCreateInfo layout = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 1, .pBindings = &binding,
    };
    CREATE(gpu.ui_textures, vkCreateDescriptorSetLayout, gpu.device, &layout);
    const VkDescriptorPoolSize size = {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1};
    const VkDescriptorPoolCreateInfo pool = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &size,
    };
    CREATE(gpu.font.descriptors, vkCreateDescriptorPool, gpu.device, &pool);
    const VkDescriptorSetAllocateInfo allocate = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = gpu.font.descriptors,
        .descriptorSetCount = 1, .pSetLayouts = &gpu.ui_textures,
    };
    if (!success(vkAllocateDescriptorSets(gpu.device, &allocate, &gpu.atlas), "allocate UI set")) {
        return false;
    }
    const VkDescriptorImageInfo info = texture_info(&gpu.font, 0);
    const VkWriteDescriptorSet write = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = gpu.atlas,
        .dstBinding = 1, .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .pImageInfo = &info,
    };
    vkUpdateDescriptorSets(gpu.device, 1, &write, 0, NULL);
    for (size_t i = 0; i < FRAME_COUNT; ++i) {
        frame *f = &gpu.frames[i];
        if (!map_buffer(&f->instances, UI_MAX_QUADS * sizeof(ui_quad),
                        VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, &f->mapped)) {
            return false;
        }
    }
    return create_pipeline(true);
}

bool graphics_replace(const olivia_mesh *mesh, const olivia_pbr *surface) {
    if (!mesh || !gpu.asset.index_count || gpu.unfinished.staging.handle ||
        (surface != NULL) != (gpu.asset.draw_count != 0) || (surface && mesh != &surface->mesh)) {
        return false;
    }
    // The old asset can still be referenced by either frame. Leave both
    // fences signaled so even a rejected upload can resume drawing.
    VkFence fences[FRAME_COUNT];
    for (uint32_t i = 0; i < FRAME_COUNT; ++i) {
        fences[i] = gpu.frames[i].done;
    }
    if (!success(vkWaitForFences(gpu.device, FRAME_COUNT, fences, VK_TRUE, UINT64_MAX),
                 "wait for mesh frames")) {
        return false;
    }
    mesh_resources replacement = {0};
    if (!upload_asset(&replacement, mesh, surface)) {
        destroy_asset(&replacement);
        return false;
    }
    destroy_asset(&gpu.asset);
    gpu.asset = replacement;
    return true;
}

void graphics_shutdown(void) {
    if (gpu.device) {
        vkDeviceWaitIdle(gpu.device);
        if (gpu.surface) {
            destroy_swapchain();
        } else {
            destroy_image(&gpu.frames[0].depth);
            destroy_image(&gpu.preview);
            destroy_buffer(&gpu.readback);
        }
        destroy_asset(&gpu.asset);
        destroy_asset(&gpu.unfinished);
        destroy_asset(&gpu.font);
        vkDestroyPipeline(gpu.device, gpu.ui_pipeline, NULL);
        vkDestroyPipelineLayout(gpu.device, gpu.ui_layout, NULL);
        vkDestroyDescriptorSetLayout(gpu.device, gpu.ui_textures, NULL);
        vkDestroyPipeline(gpu.device, gpu.pipeline, NULL);
        vkDestroyPipelineLayout(gpu.device, gpu.layout, NULL);
        vkDestroyDescriptorSetLayout(gpu.device, gpu.texture_layout, NULL);
        vkDestroySampler(gpu.device, gpu.sampler, NULL);
        for (uint32_t i = 0; i < FRAME_COUNT; ++i) {
            if (gpu.frames[i].mapped) {
                vkUnmapMemory(gpu.device, gpu.frames[i].instances.memory);
            }
            destroy_buffer(&gpu.frames[i].instances);
            vkDestroyFence(gpu.device, gpu.frames[i].done, NULL);
            vkDestroySemaphore(gpu.device, gpu.frames[i].acquired, NULL);
        }
        vkDestroyCommandPool(gpu.device, gpu.pool, NULL);
        vkDestroyDevice(gpu.device, NULL);
    }
    if (gpu.surface) {
        vkDestroySurfaceKHR(gpu.instance, gpu.surface, NULL);
    }
    if (gpu.instance) {
        vkDestroyInstance(gpu.instance, NULL);
    }
    gpu = (struct renderer){0};
}

static void record_overlay(frame *slot, const ui_output *overlay) {
    // The fence for this slot has signaled. The other slot can still be in use.
    if (slot->source != overlay || slot->generation != overlay->generation) {
        memcpy(slot->mapped, overlay->quads, overlay->count * sizeof(ui_quad));
        slot->source = overlay;
        slot->generation = overlay->generation;
    }
    const float scale[4] = {2.0f / gpu.extent.width, -2.0f / gpu.extent.height};
    const VkDeviceSize offset = 0;
    const VkCommandBuffer cmd = slot->commands;
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, gpu.ui_pipeline);
    vkCmdPushConstants(cmd, gpu.ui_layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof scale, scale);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, gpu.ui_layout,
                            0, 1, &gpu.atlas, 0, NULL);
    vkCmdBindVertexBuffers(cmd, 0, 1, &slot->instances.handle, &offset);
    vkCmdDraw(cmd, 4, overlay->count, 0, 0);
}

static void set_viewport(VkCommandBuffer cmd, VkRect2D rect) {
    const VkViewport viewport = {
        .x = (float)rect.offset.x,
        .y = (float)rect.offset.y + rect.extent.height,
        .width = (float)rect.extent.width,
        .height = -(float)rect.extent.height,
        .maxDepth = 1.0f,
    };
    vkCmdSetViewport(cmd, 0, 1, &viewport);
    vkCmdSetScissor(cmd, 0, 1, &rect);
}

static void record_game(VkCommandBuffer cmd, const float *transform, VkRect2D rect) {
    const mesh_resources *asset = &gpu.asset;
    set_viewport(cmd, rect);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, gpu.pipeline);
    vkCmdPushConstants(cmd, gpu.layout, gpu.stages, 0, gpu.transform_bytes, transform);
    if (asset->index_count) {
        const VkDeviceSize offsets[] = {0, asset->normal_offset};
        const VkBuffer buffers[] = {asset->geometry.handle, asset->geometry.handle};
        vkCmdBindVertexBuffers(cmd, 0, asset->draw_count ? 2 : 1, buffers, offsets);
        vkCmdBindIndexBuffer(cmd, asset->geometry.handle, asset->index_offset, VK_INDEX_TYPE_UINT16);
        if (!asset->draw_count) {
            vkCmdDrawIndexed(cmd, asset->index_count, 1, 0, 0, 0);
        }
        for (uint32_t i = 0; i < asset->draw_count; ++i) {
            const draw *range = &asset->draws[i];
            vkCmdPushConstants(cmd, gpu.layout, gpu.stages, gpu.transform_bytes,
                               sizeof range->material, range->material);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, gpu.layout,
                                    0, 1, &range->textures, 0, NULL);
            vkCmdDrawIndexed(cmd, range->index_count, 1, range->first_index, 0, 0);
        }
    } else {
        vkCmdDraw(cmd, 3, 1, 0, 0);
    }
}

static bool record_draw(frame *slot, VkImage output, VkImageView view,
                        const float *transform, const ui_output *overlay, const ui_rect *game) {
    const mesh_resources *asset = &gpu.asset;
    const VkCommandBuffer cmd = slot->commands;
    const VkCommandBufferBeginInfo begin = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };
    if (!success(vkBeginCommandBuffer(cmd, &begin), "begin commands")) {
        return false;
    }
    // The clear discards the previous frame, so the old contents need no read.
    VkImageMemoryBarrier2 barriers[2];
    barriers[0] = (VkImageMemoryBarrier2){
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
        .dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
        .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        .newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = output,
        .subresourceRange = color,
    };
    VkDependencyInfo dependency = {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = barriers,
    };
    if (asset->index_count) {
        // The slot fence protects reuse independently of swapchain acquisition.
        const VkPipelineStageFlags2 tests = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT |
                                            VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
        barriers[1] = (VkImageMemoryBarrier2){
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
            .srcStageMask = tests,
            .srcAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
            .dstStageMask = tests,
            .dstAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
                             VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
            .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
            .newLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = slot->depth.handle,
            .subresourceRange = depth,
        };
        dependency.imageMemoryBarrierCount = 2;
    }
    vkCmdPipelineBarrier2(cmd, &dependency);
    const VkRenderingAttachmentInfo attachment = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = view,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue.color.float32 = {0.018f, 0.026f, 0.055f, 1.0f},
    };
    const VkRenderingAttachmentInfo depth_attachment = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = slot->depth.view,
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .clearValue.depthStencil.depth = 1.0f,
    };
    const VkRenderingInfo rendering = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea.extent = gpu.extent,
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &attachment,
        .pDepthAttachment = asset->index_count ? &depth_attachment : NULL,
    };
    vkCmdBeginRendering(cmd, &rendering);
    if (!game) {
        record_game(cmd, transform, rendering.renderArea);
    } else if (game->width > 0 && game->height > 0 && game->x >= 0 && game->y >= 0 &&
               (uint32_t)game->x + (uint32_t)game->width <= gpu.extent.width &&
               (uint32_t)game->y + (uint32_t)game->height <= gpu.extent.height) {
        record_game(cmd, transform, (VkRect2D){{game->x, game->y}, {game->width, game->height}});
    }
    if (overlay) {
        if (game) {
            set_viewport(cmd, rendering.renderArea);
        }
        record_overlay(slot, overlay);
    }
    vkCmdEndRendering(cmd);
    dependency.imageMemoryBarrierCount = 1;
    barriers[0].srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
    barriers[0].dstStageMask = gpu.surface ? VK_PIPELINE_STAGE_2_NONE : VK_PIPELINE_STAGE_2_COPY_BIT;
    barriers[0].dstAccessMask = gpu.surface ? VK_ACCESS_2_NONE : VK_ACCESS_2_TRANSFER_READ_BIT;
    barriers[0].oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    barriers[0].newLayout = gpu.surface ? VK_IMAGE_LAYOUT_PRESENT_SRC_KHR :
                                          VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    vkCmdPipelineBarrier2(cmd, &dependency);
    return success(vkEndCommandBuffer(cmd), "end commands");
}

static bool record_readback(VkCommandBuffer cmd) {
    const VkCommandBufferBeginInfo begin = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };
    if (!success(vkBeginCommandBuffer(cmd, &begin), "begin readback")) {
        return false;
    }
    const VkBufferImageCopy copy = {
        .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .imageExtent = {gpu.extent.width, gpu.extent.height, 1},
    };
    vkCmdCopyImageToBuffer(cmd, gpu.preview.handle, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                           gpu.readback.handle, 1, &copy);
    const VkMemoryBarrier2 host = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
        .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT,
        .dstAccessMask = VK_ACCESS_2_HOST_READ_BIT,
    };
    const VkDependencyInfo dependency = {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .memoryBarrierCount = 1,
        .pMemoryBarriers = &host,
    };
    vkCmdPipelineBarrier2(cmd, &dependency);
    return success(vkEndCommandBuffer(cmd), "end readback");
}

static bool submit_preview(const frame *slot) {
    const VkSubmitInfo submit = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .commandBufferCount = 1,
        .pCommandBuffers = &slot->commands,
    };
    return success(vkResetFences(gpu.device, 1, &slot->done), "reset preview fence") &&
           success(vkQueueSubmit(gpu.queue, 1, &submit, slot->done), "submit preview") &&
           success(vkWaitForFences(gpu.device, 1, &slot->done, VK_TRUE, UINT64_MAX), "wait for preview");
}

bool graphics_preview(const olivia_mesh *mesh, const olivia_pbr *surface,
                      const float *transform, uint8_t *rgba, double *render_s, double *readback_s) {
    if (gpu.instance || !mesh || (surface && mesh != &surface->mesh) || !transform ||
        !rgba || !render_s || !readback_s) {
        return false;
    }
    gpu.extent = (VkExtent2D){GRAPHICS_PREVIEW_WIDTH, GRAPHICS_PREVIEW_HEIGHT};
    frame *slot = &gpu.frames[0];
    void *pixels;
    if (!init_renderer(mesh, surface, false) || !create_depth(slot) ||
        !create_image(&gpu.preview, gpu.format, gpu.extent, 1,
                      VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                      VK_IMAGE_ASPECT_COLOR_BIT) ||
        !map_buffer(&gpu.readback, GRAPHICS_PREVIEW_BYTES, VK_BUFFER_USAGE_TRANSFER_DST_BIT, &pixels)) {
        graphics_shutdown();
        return false;
    }
    // A fence between submissions lets us measure each phase independently
    // and reuse the sole command buffer. Only read the coherent map after
    // the second fence signals. Shutdown frees the map with its allocation.
    const double start = platform_time_s();
    const bool drawn = record_draw(slot, gpu.preview.handle, gpu.preview.view, transform, NULL, NULL) &&
                       submit_preview(slot);
    const double copy = platform_time_s();
    const bool ready = drawn && record_readback(slot->commands) && submit_preview(slot);
    if (ready) {
        memcpy(rgba, pixels, GRAPHICS_PREVIEW_BYTES);
        *render_s = copy - start;
        *readback_s = platform_time_s() - copy;
    }
    graphics_shutdown();
    return ready;
}

bool graphics_presented(void) {
    return gpu.presented;
}

bool graphics_draw(const float *transform, const ui_output *overlay, const ui_rect *game) {
    gpu.presented = false;
    if (gpu.unfinished.staging.handle) {
        return false;
    }
#ifdef OLIVIA_BENCHMARK
    graphics_wait_s = -1.0; // Only count frames that reach presentation.
#endif
    if (gpu.extent.width != platform_width() || gpu.extent.height != platform_height()) {
        if (!create_swapchain()) {
            return false;
        }
    }
    if (!gpu.extent.width || !gpu.extent.height) {
        return true;
    }
    frame *current = &gpu.frames[gpu.next_frame];
#ifdef OLIVIA_BENCHMARK
    double start_s = platform_time_s();
#endif
    if (!success(vkWaitForFences(gpu.device, 1, &current->done, VK_TRUE, UINT64_MAX), "wait for frame")) {
        return false;
    }
    uint32_t index;
    VkResult result = vkAcquireNextImageKHR(gpu.device, gpu.swapchain, 100000000, current->acquired,
                                           VK_NULL_HANDLE, &index);
#ifdef OLIVIA_BENCHMARK
    const double acquire_s = platform_time_s() - start_s;
#endif
    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        return create_swapchain();
    }
    if (result == VK_TIMEOUT) {
        return true;
    }
    if (result != VK_SUBOPTIMAL_KHR && !success(result, "acquire image")) {
        return false;
    }
    if (!record_draw(current, gpu.images[index], gpu.targets[index].view, transform, overlay, game) ||
        !success(vkResetFences(gpu.device, 1, &current->done), "reset frame fence")) {
        return false;
    }
    const VkPipelineStageFlags wait = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    const VkSubmitInfo submit = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &current->acquired,
        .pWaitDstStageMask = &wait,
        .commandBufferCount = 1,
        .pCommandBuffers = &current->commands,
        .signalSemaphoreCount = 1,
        .pSignalSemaphores = &gpu.targets[index].rendered,
    };
    if (!success(vkQueueSubmit(gpu.queue, 1, &submit, current->done), "submit frame")) {
        return false;
    }
    gpu.next_frame = (gpu.next_frame + 1) % FRAME_COUNT;
    const VkPresentInfoKHR present = {
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &gpu.targets[index].rendered,
        .swapchainCount = 1,
        .pSwapchains = &gpu.swapchain,
        .pImageIndices = &index,
    };
#ifdef OLIVIA_BENCHMARK
    start_s = platform_time_s();
#endif
    result = vkQueuePresentKHR(gpu.queue, &present);
    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        return create_swapchain();
    }
#ifdef OLIVIA_BENCHMARK
    graphics_wait_s = acquire_s + (platform_time_s() - start_s);
#endif
    gpu.presented = result == VK_SUBOPTIMAL_KHR || success(result, "present frame");
    return gpu.presented;
}
