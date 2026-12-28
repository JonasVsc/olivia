#include "graphics.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

#include "../platform/platform.h"
#include "../platform/surface.h"
#include "mesh_spv.h"
#include "triangle_spv.h"

enum { FRAME_COUNT = 2 };

typedef struct frame {
    VkCommandBuffer commands;
    VkFence done;
    VkSemaphore acquired;
    VkImage depth;
    VkDeviceMemory depth_memory;
    VkImageView depth_view;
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
    uint32_t transform_bytes;
    VkBuffer geometry;
    VkDeviceMemory geometry_memory;
    VkDeviceSize index_offset;
    uint32_t index_count;
    VkFormat depth_format;
    VkFormat format;
    VkSwapchainKHR swapchain;
    VkExtent2D extent;
    uint32_t image_count;
    VkImage *images;
    target *targets;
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

static bool create_instance(void) {
    const VkApplicationInfo app = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "Olivia",
        .apiVersion = VK_API_VERSION_1_3,
    };
    const char *extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, platform_surface_extension()};
    const VkInstanceCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &app,
        .enabledExtensionCount = 2,
        .ppEnabledExtensionNames = extensions,
    };
    CREATE(gpu.instance, vkCreateInstance, &info);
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
        if ((queues[index].queueFlags & VK_QUEUE_GRAPHICS_BIT) &&
            vkGetPhysicalDeviceSurfaceSupportKHR(device, index, gpu.surface, &present) == VK_SUCCESS &&
            present) {
            break;
        }
    }
    free(queues);
    *family = index;
    return index < count;
}

static bool choose_format(VkPhysicalDevice device) {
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
        (gpu.index_count && !choose_depth_format(physical)) || !choose_format(physical)) {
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
    // along with swapchain support before accepting this adapter.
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
        .enabledExtensionCount = 1,
        .ppEnabledExtensionNames = &extension,
    };
    VkDevice device;
    if (!success(vkCreateDevice(physical, &info, NULL, &device), "vkCreateDevice")) {
        gpu.format = VK_FORMAT_UNDEFINED;
        return false;
    }
    gpu.physical = physical;
    gpu.device = device;
    vkGetDeviceQueue(device, *family, 0, &gpu.queue);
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
        fputs("Olivia needs Vulkan 1.3 with dynamic rendering, a graphics/present queue "
              "and an RGBA8 or BGRA8 UNORM swapchain.\n", stderr);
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
        .commandBufferCount = FRAME_COUNT,
    };
    VkCommandBuffer buffers[FRAME_COUNT];
    if (!success(vkAllocateCommandBuffers(gpu.device, &allocate, buffers), "allocate commands")) {
        return false;
    }
    const VkFenceCreateInfo fence = {
        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
        .flags = VK_FENCE_CREATE_SIGNALED_BIT,
    };
    for (uint32_t i = 0; i < FRAME_COUNT; ++i) {
        gpu.frames[i].commands = buffers[i];
        CREATE(gpu.frames[i].done, vkCreateFence, gpu.device, &fence);
        CREATE(gpu.frames[i].acquired, vkCreateSemaphore, gpu.device, &semaphore_info);
    }
    return true;
}

static bool allocate_memory(VkMemoryRequirements requirements, VkMemoryPropertyFlags flags,
                            VkDeviceMemory *memory) {
    VkPhysicalDeviceMemoryProperties properties;
    vkGetPhysicalDeviceMemoryProperties(gpu.physical, &properties);
    for (uint32_t i = 0; i < properties.memoryTypeCount; ++i) {
        if ((requirements.memoryTypeBits & (1u << i)) &&
            (properties.memoryTypes[i].propertyFlags & flags) == flags) {
            const VkMemoryAllocateInfo info = {
                .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                .allocationSize = requirements.size,
                .memoryTypeIndex = i,
            };
            CREATE(*memory, vkAllocateMemory, gpu.device, &info);
            return true;
        }
    }
    fputs("Vulkan: no compatible memory type.\n", stderr);
    return false;
}

static bool upload_mesh(const olivia_mesh *mesh) {
    // Use one immutable allocation for both bindings. Each xyz tuple
    // occupies 12 bytes, so the first index is already 16-bit aligned.
    gpu.index_offset = (VkDeviceSize)mesh->vertex_count * 3 * sizeof(float);
    const VkDeviceSize index_bytes = (VkDeviceSize)mesh->index_count * sizeof(uint16_t);
    if (gpu.index_offset + index_bytes > SIZE_MAX) {
        return false;
    }
    const VkBufferCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = gpu.index_offset + index_bytes,
        .usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
    };
    CREATE(gpu.geometry, vkCreateBuffer, gpu.device, &info);
    VkMemoryRequirements requirements;
    vkGetBufferMemoryRequirements(gpu.device, gpu.geometry, &requirements);
    const VkMemoryPropertyFlags flags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                        VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    if (!allocate_memory(requirements, flags, &gpu.geometry_memory) ||
        !success(vkBindBufferMemory(gpu.device, gpu.geometry, gpu.geometry_memory, 0), "bind mesh")) {
        return false;
    }
    void *data;
    if (!success(vkMapMemory(gpu.device, gpu.geometry_memory, 0, info.size, 0, &data), "map mesh")) {
        return false;
    }
    memcpy(data, mesh->positions, (size_t)gpu.index_offset);
    memcpy((char *)data + gpu.index_offset, mesh->indices, (size_t)index_bytes);
    vkUnmapMemory(gpu.device, gpu.geometry_memory);
    return true;
}

static bool create_pipeline(void) {
    const bool indexed = gpu.index_count != 0;
    const VkPushConstantRange transform = {VK_SHADER_STAGE_VERTEX_BIT, 0, gpu.transform_bytes};
    const VkPipelineLayoutCreateInfo layout = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &transform,
    };
    CREATE(gpu.layout, vkCreatePipelineLayout, gpu.device, &layout);
    const VkShaderModuleCreateInfo module = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = indexed ? sizeof(mesh_spv) : sizeof(triangle_spv),
        .pCode = indexed ? mesh_spv : triangle_spv,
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
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                          VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
    };
    const VkGraphicsPipelineCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = &rendering,
        .stageCount = 2,
        .pStages = stages,
        .pVertexInputState = &(VkPipelineVertexInputStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
            .vertexBindingDescriptionCount = indexed,
            .pVertexBindingDescriptions = &(VkVertexInputBindingDescription){
                .stride = 3 * sizeof(float), .inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
            },
            .vertexAttributeDescriptionCount = indexed,
            .pVertexAttributeDescriptions = &(VkVertexInputAttributeDescription){
                .format = VK_FORMAT_R32G32B32_SFLOAT,
            },
        },
        .pInputAssemblyState = &(VkPipelineInputAssemblyStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
            .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
        },
        .pViewportState = &(VkPipelineViewportStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
            .viewportCount = 1, .scissorCount = 1,
        },
        .pRasterizationState = &(VkPipelineRasterizationStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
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
        .layout = gpu.layout,
    };
    VkResult result = vkCreateGraphicsPipelines(gpu.device, VK_NULL_HANDLE, 1, &info, NULL,
                                                &gpu.pipeline);
    vkDestroyShaderModule(gpu.device, shader, NULL);
    return success(result, "create graphics pipeline");
}

static void destroy_swapchain(void) {
    for (uint32_t i = 0; i < FRAME_COUNT; ++i) {
        frame *slot = &gpu.frames[i];
        vkDestroyImageView(gpu.device, slot->depth_view, NULL);
        vkDestroyImage(gpu.device, slot->depth, NULL);
        vkFreeMemory(gpu.device, slot->depth_memory, NULL);
        slot->depth_view = VK_NULL_HANDLE;
        slot->depth = VK_NULL_HANDLE;
        slot->depth_memory = VK_NULL_HANDLE;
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

static bool create_depth(frame *slot) {
    const VkImageCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = gpu.depth_format,
        .extent = {gpu.extent.width, gpu.extent.height, 1},
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
    };
    CREATE(slot->depth, vkCreateImage, gpu.device, &info);
    VkMemoryRequirements requirements;
    vkGetImageMemoryRequirements(gpu.device, slot->depth, &requirements);
    if (!allocate_memory(requirements, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &slot->depth_memory) ||
        !success(vkBindImageMemory(gpu.device, slot->depth, slot->depth_memory, 0), "bind depth")) {
        return false;
    }
    const VkImageViewCreateInfo view = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = slot->depth,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = gpu.depth_format,
        .subresourceRange = depth,
    };
    CREATE(slot->depth_view, vkCreateImageView, gpu.device, &view);
    return true;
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
    if (gpu.index_count) {
        for (uint32_t i = 0; i < FRAME_COUNT; ++i) {
            if (!create_depth(&gpu.frames[i])) {
                return false;
            }
        }
    }
    return true;
}

bool graphics_init(const olivia_mesh *mesh) {
    uint32_t family;
    gpu.index_count = mesh ? mesh->index_count : 0;
    gpu.transform_bytes = mesh ? 16 * sizeof(float) : 4 * sizeof(float);
    if (!create_instance() || !select_device(&family) || !create_frames(family) ||
        (mesh && !upload_mesh(mesh)) || !create_pipeline() || !create_swapchain()) {
        graphics_shutdown();
        return false;
    }
    return true;
}

void graphics_shutdown(void) {
    if (gpu.device) {
        vkDeviceWaitIdle(gpu.device);
        destroy_swapchain();
        vkDestroyBuffer(gpu.device, gpu.geometry, NULL);
        vkFreeMemory(gpu.device, gpu.geometry_memory, NULL);
        vkDestroyPipeline(gpu.device, gpu.pipeline, NULL);
        vkDestroyPipelineLayout(gpu.device, gpu.layout, NULL);
        for (uint32_t i = 0; i < FRAME_COUNT; ++i) {
            vkDestroyFence(gpu.device, gpu.frames[i].done, NULL);
            vkDestroySemaphore(gpu.device, gpu.frames[i].acquired, NULL);
        }
        vkDestroyCommandPool(gpu.device, gpu.pool, NULL);
        vkDestroyDevice(gpu.device, NULL);
    }
    if (gpu.instance) {
        vkDestroySurfaceKHR(gpu.instance, gpu.surface, NULL);
        vkDestroyInstance(gpu.instance, NULL);
    }
    gpu = (struct renderer){0};
}

static bool record_draw(const frame *slot, uint32_t index, const float *transform) {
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
        .image = gpu.images[index],
        .subresourceRange = color,
    };
    VkDependencyInfo dependency = {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = barriers,
    };
    if (gpu.index_count) {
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
            .image = slot->depth,
            .subresourceRange = depth,
        };
        dependency.imageMemoryBarrierCount = 2;
    }
    vkCmdPipelineBarrier2(cmd, &dependency);
    const VkRenderingAttachmentInfo attachment = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = gpu.targets[index].view,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue.color.float32 = {0.018f, 0.026f, 0.055f, 1.0f},
    };
    const VkRenderingAttachmentInfo depth_attachment = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = slot->depth_view,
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
        .pDepthAttachment = gpu.index_count ? &depth_attachment : NULL,
    };
    const VkViewport viewport = {
        .y = (float)gpu.extent.height,
        .width = (float)gpu.extent.width,
        .height = -(float)gpu.extent.height,
        .maxDepth = 1.0f,
    };
    vkCmdBeginRendering(cmd, &rendering);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, gpu.pipeline);
    vkCmdSetViewport(cmd, 0, 1, &viewport);
    vkCmdSetScissor(cmd, 0, 1, &rendering.renderArea);
    vkCmdPushConstants(cmd, gpu.layout, VK_SHADER_STAGE_VERTEX_BIT, 0, gpu.transform_bytes, transform);
    if (gpu.index_count) {
        const VkDeviceSize offset = 0;
        vkCmdBindVertexBuffers(cmd, 0, 1, &gpu.geometry, &offset);
        vkCmdBindIndexBuffer(cmd, gpu.geometry, gpu.index_offset, VK_INDEX_TYPE_UINT16);
        vkCmdDrawIndexed(cmd, gpu.index_count, 1, 0, 0, 0);
    } else {
        vkCmdDraw(cmd, 3, 1, 0, 0);
    }
    vkCmdEndRendering(cmd);
    dependency.imageMemoryBarrierCount = 1;
    barriers[0].srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
    barriers[0].dstStageMask = VK_PIPELINE_STAGE_2_NONE;
    barriers[0].dstAccessMask = VK_ACCESS_2_NONE;
    barriers[0].oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    barriers[0].newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    vkCmdPipelineBarrier2(cmd, &dependency);
    return success(vkEndCommandBuffer(cmd), "end commands");
}

bool graphics_draw(const float *transform) {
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
    const frame *current = &gpu.frames[gpu.next_frame];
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
    if (!record_draw(current, index, transform) ||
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
    return result == VK_SUBOPTIMAL_KHR || success(result, "present frame");
}
