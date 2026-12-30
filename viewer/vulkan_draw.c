#include "vulkan.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


#define WIDTH 512
#define HEIGHT 512
#define CHECK(call) do { VkResult _r = (call); if (_r != VK_SUCCESS) { fprintf(stderr, "%s -> %d\n", #call, _r); return 2; } } while (0)

static uint8_t *read_file(const char *path, size_t *size) {
    FILE *file = fopen(path, "rb");
    if (!file) { fprintf(stderr, "missing %s\n", path); return NULL; }
    fseek(file, 0, SEEK_END);
    long length = ftell(file);
    fseek(file, 0, SEEK_SET);
    uint8_t *data = malloc((size_t)length);
    if (!data || fread(data, 1, (size_t)length, file) != (size_t)length) { fclose(file); free(data); return NULL; }
    fclose(file);
    *size = (size_t)length;
    return data;
}

static uint32_t find_memory(VkPhysicalDevice gpu, uint32_t bits, VkMemoryPropertyFlags flags) {
    VkPhysicalDeviceMemoryProperties props;
    vkGetPhysicalDeviceMemoryProperties(gpu, &props);
    for (uint32_t i = 0; i < props.memoryTypeCount; i++) {
        if ((bits & (1u << i)) && (props.memoryTypes[i].propertyFlags & flags) == flags) return i;
    }
    return UINT32_MAX;
}

typedef struct {
    VkBuffer buffer;
    VkDeviceMemory memory;
    VkDeviceAddress address;
    void *mapped;
    VkDeviceSize size;
} Buffer;

static int make_buffer(VkPhysicalDevice gpu, VkDevice device, VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags flags, Buffer *out) {
    VkBufferCreateInfo info = { .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = size, .usage = usage, .sharingMode = VK_SHARING_MODE_EXCLUSIVE };
    if (vkCreateBuffer(device, &info, NULL, &out->buffer) != VK_SUCCESS) return 0;
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(device, out->buffer, &req);
    VkMemoryAllocateFlagsInfo flags_info = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO, .flags = (usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT) ? VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT : 0 };
    uint32_t type = find_memory(gpu, req.memoryTypeBits, flags);
    if (type == UINT32_MAX) return 0;
    VkMemoryAllocateInfo alloc = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = flags_info.flags ? &flags_info : NULL, .allocationSize = req.size, .memoryTypeIndex = type };
    if (vkAllocateMemory(device, &alloc, NULL, &out->memory) != VK_SUCCESS) return 0;
    vkBindBufferMemory(device, out->buffer, out->memory, 0);
    out->size = size;
    out->mapped = NULL;
    out->address = 0;
    if (flags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) vkMapMemory(device, out->memory, 0, size, 0, &out->mapped);
    if (usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT) {
        VkBufferDeviceAddressInfo addr = { .sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, .buffer = out->buffer };
        out->address = vkGetBufferDeviceAddress(device, &addr);
    }
    return 1;
}

typedef struct {
    VkImage image;
    VkDeviceMemory memory;
    VkImageView view;
    uint32_t width, height, levels;
    VkFormat format;
} Image;

static int make_image(VkPhysicalDevice gpu, VkDevice device, uint32_t width, uint32_t height, uint32_t levels, VkFormat format, VkImageUsageFlags usage, VkImageAspectFlags aspect, Image *out) {
    VkImageCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = format,
        .extent = { width, height, 1 },
        .mipLevels = levels,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    if (vkCreateImage(device, &info, NULL, &out->image) != VK_SUCCESS) return 0;
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(device, out->image, &req);
    uint32_t type = find_memory(gpu, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (type == UINT32_MAX) type = find_memory(gpu, req.memoryTypeBits, 0);
    VkMemoryAllocateInfo alloc = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = req.size, .memoryTypeIndex = type };
    if (vkAllocateMemory(device, &alloc, NULL, &out->memory) != VK_SUCCESS) return 0;
    vkBindImageMemory(device, out->image, out->memory, 0);
    VkImageViewCreateInfo view = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = out->image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = format,
        .subresourceRange = { aspect, 0, levels, 0, 1 },
    };
    if (vkCreateImageView(device, &view, NULL, &out->view) != VK_SUCCESS) return 0;
    out->width = width;
    out->height = height;
    out->levels = levels;
    out->format = format;
    return 1;
}

static void barrier(VkCommandBuffer cmd, VkImage image, VkImageLayout from, VkImageLayout to, VkAccessFlags src, VkAccessFlags dst, VkImageAspectFlags aspect, uint32_t levels) {
    VkImageMemoryBarrier b = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .srcAccessMask = src,
        .dstAccessMask = dst,
        .oldLayout = from,
        .newLayout = to,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = image,
        .subresourceRange = { aspect, 0, levels, 0, 1 },
    };
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, NULL, 0, NULL, 1, &b);
}

static VkFormat ktx_format(uint32_t internal) {
    if (internal == 0x93D4) return VK_FORMAT_ASTC_6x6_SRGB_BLOCK;
    if (internal == 0x93D0) return VK_FORMAT_ASTC_4x4_SRGB_BLOCK;
    if (internal == 0x93D7) return VK_FORMAT_ASTC_8x8_SRGB_BLOCK;
    if (internal == 0x93B4) return VK_FORMAT_ASTC_6x6_UNORM_BLOCK;
    return VK_FORMAT_UNDEFINED;
}

static uint32_t metal_format(uint32_t internal) {
    if (internal == 0x93D4) return 190;
    if (internal == 0x93B4) return 189;
    return 190;
}

static int upload_ktx(VkPhysicalDevice gpu, VkDevice device, VkCommandBuffer cmd, VkQueue queue, const char *path, Image *image, Buffer *staging) {
    size_t size = 0;
    uint8_t *data = read_file(path, &size);
    if (!data || size < 64) return 0;
    uint32_t internal, width, height, faces, levels, kv;
    memcpy(&internal, data + 28, 4);
    memcpy(&width, data + 36, 4);
    memcpy(&height, data + 40, 4);
    memcpy(&faces, data + 52, 4);
    memcpy(&levels, data + 56, 4);
    memcpy(&kv, data + 60, 4);
    VkFormat format = ktx_format(internal);
    if (format == VK_FORMAT_UNDEFINED || faces != 1 || levels < 1) { fprintf(stderr, "unsupported ktx %s\n", path); free(data); return 0; }
    if (!make_image(gpu, device, width, height, levels, format, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, image)) { free(data); return 0; }
    size_t offset = 64 + kv;
    size_t payload = 0;
    size_t cursor = offset;
    for (uint32_t level = 0; level < levels; level++) {
        uint32_t bytes;
        memcpy(&bytes, data + cursor, 4);
        payload += bytes;
        cursor += 4 + bytes;
    }
    if (!make_buffer(gpu, device, payload, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, staging)) { free(data); return 0; }
    cursor = offset;
    size_t written = 0;
    VkBufferImageCopy *copies = calloc(levels, sizeof(VkBufferImageCopy));
    for (uint32_t level = 0; level < levels; level++) {
        uint32_t bytes;
        memcpy(&bytes, data + cursor, 4);
        cursor += 4;
        memcpy((uint8_t *)staging->mapped + written, data + cursor, bytes);
        copies[level] = (VkBufferImageCopy){
            .bufferOffset = written,
            .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, level, 0, 1 },
            .imageExtent = { width >> level ? width >> level : 1, height >> level ? height >> level : 1, 1 },
        };
        written += bytes;
        cursor += bytes;
    }
    free(data);
    VkCommandBufferBeginInfo begin = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT };
    vkBeginCommandBuffer(cmd, &begin);
    barrier(cmd, image->image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, VK_ACCESS_TRANSFER_WRITE_BIT, VK_IMAGE_ASPECT_COLOR_BIT, levels);
    vkCmdCopyBufferToImage(cmd, staging->buffer, image->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, levels, copies);
    barrier(cmd, image->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_ASPECT_COLOR_BIT, levels);
    vkEndCommandBuffer(cmd);
    VkSubmitInfo submit = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cmd };
    vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE);
    vkQueueWaitIdle(queue);
    free(copies);
    image->format = format;
    return (int)internal;
}

static void perspective(float *m, float fovy, float aspect, float near, float far) {
    float f = 1.0f / tanf(fovy * 0.5f);
    memset(m, 0, 64);
    m[0] = f / aspect;
    m[5] = f;
    m[10] = far / (near - far);
    m[11] = -1.0f;
    m[14] = (far * near) / (near - far);
}

static void look_at(float *m, const float *eye, const float *target) {
    float f[3] = { target[0] - eye[0], target[1] - eye[1], target[2] - eye[2] };
    float fl = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    f[0] /= fl; f[1] /= fl; f[2] /= fl;
    float up[3] = { 0, 1, 0 };
    float s[3] = { f[1] * up[2] - f[2] * up[1], f[2] * up[0] - f[0] * up[2], f[0] * up[1] - f[1] * up[0] };
    float sl = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
    s[0] /= sl; s[1] /= sl; s[2] /= sl;
    float u[3] = { s[1] * f[2] - s[2] * f[1], s[2] * f[0] - s[0] * f[2], s[0] * f[1] - s[1] * f[0] };
    memset(m, 0, 64);
    m[0] = s[0]; m[4] = s[1]; m[8] = s[2];
    m[1] = u[0]; m[5] = u[1]; m[9] = u[2];
    m[2] = -f[0]; m[6] = -f[1]; m[10] = -f[2];
    m[12] = -(s[0] * eye[0] + s[1] * eye[1] + s[2] * eye[2]);
    m[13] = -(u[0] * eye[0] + u[1] * eye[1] + u[2] * eye[2]);
    m[14] = f[0] * eye[0] + f[1] * eye[1] + f[2] * eye[2];
    m[15] = 1.0f;
}

static void mul(float *o, const float *a, const float *b) {
    float r[16];
    for (int c = 0; c < 4; c++) for (int r0 = 0; r0 < 4; r0++) {
        r[c * 4 + r0] = a[r0] * b[c * 4] + a[4 + r0] * b[c * 4 + 1] + a[8 + r0] * b[c * 4 + 2] + a[12 + r0] * b[c * 4 + 3];
    }
    memcpy(o, r, 64);
}

static void identity(float *m) {
    memset(m, 0, 64);
    m[0] = m[5] = m[10] = m[15] = 1.0f;
}

int main(void) {
    size_t vert_size = 0, index_size = 0, json_size = 0;
    uint8_t *vertices = read_file("vertices.bin", &vert_size);
    uint8_t *indices = read_file("indices.bin", &index_size);
    uint8_t *json = read_file("draw.json", &json_size);
    size_t vert_spv_size = 0, frag_spv_size = 0;
    uint8_t *vert_spv = read_file("terrain.vert.spv", &vert_spv_size);
    uint8_t *frag_spv = read_file("terrain.frag.spv", &frag_spv_size);
    if (!vertices || !indices || !json || !vert_spv || !frag_spv) return 1;
    uint32_t vertex_count = (uint32_t)(vert_size / 76);
    uint32_t index_count = (uint32_t)(index_size / 2);
    float bounds[6] = {0}, eye[3] = {0}, target[3] = {0};
    {
        char *text = (char *)json;
        char *b = strstr(text, "\"bounds\"");
        char *e = strstr(text, "\"eye\"");
        char *t = strstr(text, "\"target\"");
        if (!b || !e || !t) return 1;
        sscanf(strchr(b, '['), "[%f, %f, %f, %f, %f, %f]", &bounds[0], &bounds[1], &bounds[2], &bounds[3], &bounds[4], &bounds[5]);
        sscanf(strchr(e, '['), "[%f, %f, %f]", &eye[0], &eye[1], &eye[2]);
        sscanf(strchr(t, '['), "[%f, %f, %f]", &target[0], &target[1], &target[2]);
    }

    VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_2 };
    VkInstanceCreateInfo ici = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app };
    VkInstance instance;
    CHECK(vkCreateInstance(&ici, NULL, &instance));
    uint32_t gpu_count = 1;
    VkPhysicalDevice gpu;
    CHECK(vkEnumeratePhysicalDevices(instance, &gpu_count, &gpu));

    VkPhysicalDeviceDescriptorIndexingFeatures indexing = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_INDEXING_FEATURES };
    VkPhysicalDeviceBufferDeviceAddressFeatures address = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES, .pNext = &indexing };
    VkPhysicalDeviceFeatures2 features = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &address };
    vkGetPhysicalDeviceFeatures2(gpu, &features);
    if (!address.bufferDeviceAddress || !features.features.shaderInt64 || !features.features.multiViewport && !features.features.multiDrawIndirect) {
        /* multiViewport is unrelated; multiview is a separate feature queried below. */
    }
    VkPhysicalDeviceMultiviewFeatures multiview = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTIVIEW_FEATURES };
    VkPhysicalDeviceFeatures2 query = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &multiview };
    vkGetPhysicalDeviceFeatures2(gpu, &query);
    if (!multiview.multiview || !features.features.shaderInt64 || !address.bufferDeviceAddress) {
        fprintf(stderr, "missing multiview/int64/device address\n");
        return 2;
    }
    VkPhysicalDeviceShaderFloat16Int8Features float16 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT16_INT8_FEATURES };
    VkPhysicalDeviceFeatures2 float_query = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &float16 };
    vkGetPhysicalDeviceFeatures2(gpu, &float_query);
    features.features.shaderInt64 = VK_TRUE;
    float16.shaderFloat16 = VK_TRUE;
    address.bufferDeviceAddress = VK_TRUE;
    indexing.runtimeDescriptorArray = VK_TRUE;
    indexing.shaderSampledImageArrayNonUniformIndexing = VK_TRUE;
    indexing.descriptorBindingPartiallyBound = VK_TRUE;
    indexing.descriptorBindingSampledImageUpdateAfterBind = VK_TRUE;
    indexing.descriptorBindingUpdateUnusedWhilePending = VK_TRUE;
    indexing.descriptorBindingVariableDescriptorCount = indexing.descriptorBindingVariableDescriptorCount;
    multiview.multiview = VK_TRUE;
    float16.pNext = NULL;
    multiview.pNext = &float16;
    indexing.pNext = &multiview;
    address.pNext = &indexing;
    features.pNext = &address;

    uint32_t family_count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(gpu, &family_count, NULL);
    VkQueueFamilyProperties *families = calloc(family_count, sizeof(*families));
    vkGetPhysicalDeviceQueueFamilyProperties(gpu, &family_count, families);
    uint32_t family = 0;
    for (uint32_t i = 0; i < family_count; i++) if (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) { family = i; break; }
    float priority = 1.0f;
    VkDeviceQueueCreateInfo qinfo = { .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = family, .queueCount = 1, .pQueuePriorities = &priority };
    VkDeviceCreateInfo dinfo = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext = &features, .queueCreateInfoCount = 1, .pQueueCreateInfos = &qinfo };
    VkDevice device;
    CHECK(vkCreateDevice(gpu, &dinfo, NULL, &device));
    VkQueue queue;
    vkGetDeviceQueue(device, family, 0, &queue);

    VkPhysicalDeviceDescriptorIndexingProperties index_props = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_INDEXING_PROPERTIES };
    VkPhysicalDeviceProperties2 props = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &index_props };
    vkGetPhysicalDeviceProperties2(gpu, &props);
    uint32_t sampled = 16;
    uint32_t samplers = 8;
    if (index_props.maxDescriptorSetUpdateAfterBindSampledImages < sampled || index_props.maxDescriptorSetUpdateAfterBindSamplers < samplers) {
        fprintf(stderr, "descriptor limits too small\n");
        return 2;
    }

    VkCommandPoolCreateInfo pool_info = { .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, .queueFamilyIndex = family };
    VkCommandPool pool;
    CHECK(vkCreateCommandPool(device, &pool_info, NULL, &pool));
    VkCommandBufferAllocateInfo cmd_info = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1 };
    VkCommandBuffer cmd;
    CHECK(vkAllocateCommandBuffers(device, &cmd_info, &cmd));

    Image tex0 = {0}, tex1 = {0}, color = {0}, depth = {0};
    Buffer staging0 = {0}, staging1 = {0};
    int internal0 = upload_ktx(gpu, device, cmd, queue, "tex0.ktx", &tex0, &staging0);
    int internal1 = upload_ktx(gpu, device, cmd, queue, "tex1.ktx", &tex1, &staging1);
    if (!internal0 || !internal1) return 2;
    if (!make_image(gpu, device, WIDTH, HEIGHT, 1, VK_FORMAT_B8G8R8A8_UNORM, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, VK_IMAGE_ASPECT_COLOR_BIT, &color)) return 2;
    if (!make_image(gpu, device, WIDTH, HEIGHT, 1, VK_FORMAT_D32_SFLOAT, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT, &depth)) return 2;

    Buffer vertex = {0}, index = {0}, global = {0}, view = {0}, instance_buf = {0}, uniforms = {0}, zeros = {0}, readback = {0};
    VkBufferUsageFlags addr_usage = VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    VkMemoryPropertyFlags host = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    if (!make_buffer(gpu, device, vert_size, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | addr_usage, host, &vertex)) return 2;
    if (!make_buffer(gpu, device, index_size, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, host, &index)) return 2;
    if (!make_buffer(gpu, device, 32, addr_usage, host, &global)) return 2;
    if (!make_buffer(gpu, device, 176, addr_usage, host, &view)) return 2;
    if (!make_buffer(gpu, device, 112, addr_usage, host, &instance_buf)) return 2;
    if (!make_buffer(gpu, device, 1008, addr_usage, host, &uniforms)) return 2;
    if (!make_buffer(gpu, device, 64, addr_usage, host, &zeros)) return 2;
    if (!make_buffer(gpu, device, WIDTH * HEIGHT * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT, host, &readback)) return 2;
    memcpy(vertex.mapped, vertices, vert_size);
    memcpy(index.mapped, indices, index_size);

    float proj[16], view_m[16], world_to_proj[16], ident[16];
    perspective(proj, 1.0f, 1.0f, 0.05f, 40.0f);
    look_at(view_m, eye, target);
    mul(world_to_proj, proj, view_m);
    identity(ident);
    memset(global.mapped, 0, 32);
    memset(view.mapped, 0, 176);
    memcpy(view.mapped, world_to_proj, 64);
    memcpy((uint8_t *)view.mapped + 128, eye, 12);
    ((uint32_t *)view.mapped)[40] = 1;
    memset(instance_buf.mapped, 0, 112);
    memcpy(instance_buf.mapped, ident, 64);
    memcpy((uint8_t *)instance_buf.mapped + 64, ident, 48);
    memset(uniforms.mapped, 0, 1008);
    memset(zeros.mapped, 0, 64);
    memcpy(uniforms.mapped, ident, 64);
    memcpy((uint8_t *)uniforms.mapped + 64, ident, 64);
    {
        float *u = uniforms.mapped;
        u[160 / 4] = 1.0f;
        u[160 / 4 + 1] = 1.0f;
        u[912 / 4] = 1.0f; u[912 / 4 + 1] = 1.0f; u[912 / 4 + 2] = 1.0f; u[912 / 4 + 3] = 1.0f;
        u[944 / 4] = 0.001417f; u[944 / 4 + 1] = 0.001521f; u[944 / 4 + 2] = 0.002088f; u[944 / 4 + 3] = 1.0f;
        u[960 / 4] = -1e-6f;
        u[836 / 4] = 1.0f;
        u[136 / 4] = 0.0f; /* timeOfDay: 0 day, 1 night, shared by both eyes later */
        u[984 / 4] = 2.2f;
        u[988 / 4] = 1.0f / 2.2f;
    }

    VkSamplerCreateInfo sampler_info = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .maxAnisotropy = 4.0f,
        .anisotropyEnable = features.features.samplerAnisotropy,
        .compareEnable = VK_FALSE,
        .minLod = 0.0f,
        .maxLod = 16.0f,
    };
    if (sampler_info.anisotropyEnable) {
        VkPhysicalDeviceFeatures supported;
        vkGetPhysicalDeviceFeatures(gpu, &supported);
        sampler_info.anisotropyEnable = supported.samplerAnisotropy;
    }
    VkSampler sampler;
    CHECK(vkCreateSampler(device, &sampler_info, NULL, &sampler));

    VkDescriptorSetLayoutBinding bindings[7];
    VkDescriptorBindingFlags binding_flags[7];
    uint32_t counts[7] = { sampled, sampled, samplers, samplers, samplers, sampled, sampled };
    VkDescriptorType types[7] = {
        VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_DESCRIPTOR_TYPE_SAMPLER,
        VK_DESCRIPTOR_TYPE_SAMPLER, VK_DESCRIPTOR_TYPE_SAMPLER, VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER,
        VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER,
    };
    for (uint32_t i = 0; i < 7; i++) {
        bindings[i] = (VkDescriptorSetLayoutBinding){ .binding = i, .descriptorType = types[i], .descriptorCount = counts[i], .stageFlags = VK_SHADER_STAGE_ALL };
        binding_flags[i] = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT;
    }
    VkDescriptorSetLayoutBindingFlagsCreateInfo binding_flags_info = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO, .bindingCount = 7, .pBindingFlags = binding_flags };
    VkDescriptorSetLayoutCreateInfo set_layout_info = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .pNext = &binding_flags_info, .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT, .bindingCount = 7, .pBindings = bindings };
    VkDescriptorSetLayout set_layout;
    CHECK(vkCreateDescriptorSetLayout(device, &set_layout_info, NULL, &set_layout));
    VkDescriptorSetLayout empty_layout;
    VkDescriptorSetLayoutCreateInfo empty_info = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };
    CHECK(vkCreateDescriptorSetLayout(device, &empty_info, NULL, &empty_layout));
    VkDescriptorSetLayout layouts[2] = { empty_layout, set_layout };
    VkPushConstantRange push = { .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, .offset = 0, .size = 128 };
    VkPipelineLayoutCreateInfo layout_info = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 2, .pSetLayouts = layouts, .pushConstantRangeCount = 1, .pPushConstantRanges = &push };
    VkPipelineLayout pipeline_layout;
    CHECK(vkCreatePipelineLayout(device, &layout_info, NULL, &pipeline_layout));

    VkDescriptorPoolSize pool_sizes[5] = {
        { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, sampled },
        { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, sampled },
        { VK_DESCRIPTOR_TYPE_SAMPLER, samplers * 3 },
        { VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, sampled },
        { VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER, sampled },
    };
    VkDescriptorPoolCreateInfo pool_ci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT, .maxSets = 1, .poolSizeCount = 5, .pPoolSizes = pool_sizes };
    VkDescriptorPool descriptor_pool;
    CHECK(vkCreateDescriptorPool(device, &pool_ci, NULL, &descriptor_pool));
    VkDescriptorSetAllocateInfo set_ai = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = descriptor_pool, .descriptorSetCount = 1, .pSetLayouts = &set_layout };
    VkDescriptorSet set;
    CHECK(vkAllocateDescriptorSets(device, &set_ai, &set));
    VkDescriptorImageInfo image_infos[2] = {
        { .sampler = VK_NULL_HANDLE, .imageView = tex0.view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL },
        { .sampler = VK_NULL_HANDLE, .imageView = tex1.view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL },
    };
    VkDescriptorImageInfo sampler_info_desc = { .sampler = sampler };
    VkWriteDescriptorSet writes[3] = {
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set, .dstBinding = 0, .dstArrayElement = 1, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .pImageInfo = &image_infos[0] },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set, .dstBinding = 0, .dstArrayElement = 2, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .pImageInfo = &image_infos[1] },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set, .dstBinding = 2, .dstArrayElement = 1, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER, .pImageInfo = &sampler_info_desc },
    };
    vkUpdateDescriptorSets(device, 3, writes, 0, NULL);

    uint32_t view_mask = 1;
    VkAttachmentDescription attachments[2] = {
        { .format = VK_FORMAT_B8G8R8A8_UNORM, .samples = VK_SAMPLE_COUNT_1_BIT, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_STORE, .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED, .finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL },
        { .format = VK_FORMAT_D32_SFLOAT, .samples = VK_SAMPLE_COUNT_1_BIT, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE, .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED, .finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL },
    };
    VkAttachmentReference color_ref = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
    VkAttachmentReference depth_ref = { 1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };
    VkSubpassDescription subpass = { .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS, .colorAttachmentCount = 1, .pColorAttachments = &color_ref, .pDepthStencilAttachment = &depth_ref };
    VkRenderPassMultiviewCreateInfo mv = { .sType = VK_STRUCTURE_TYPE_RENDER_PASS_MULTIVIEW_CREATE_INFO, .subpassCount = 1, .pViewMasks = &view_mask };
    VkRenderPassCreateInfo rp_info = { .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, .pNext = &mv, .attachmentCount = 2, .pAttachments = attachments, .subpassCount = 1, .pSubpasses = &subpass };
    VkRenderPass render_pass;
    CHECK(vkCreateRenderPass(device, &rp_info, NULL, &render_pass));
    VkImageView frame_views[2] = { color.view, depth.view };
    VkFramebufferCreateInfo fb_info = { .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, .renderPass = render_pass, .attachmentCount = 2, .pAttachments = frame_views, .width = WIDTH, .height = HEIGHT, .layers = 1 };
    VkFramebuffer framebuffer;
    CHECK(vkCreateFramebuffer(device, &fb_info, NULL, &framebuffer));

    VkShaderModule vert_module, frag_module;
    VkShaderModuleCreateInfo vs = { .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = vert_spv_size, .pCode = (const uint32_t *)vert_spv };
    VkShaderModuleCreateInfo fs = { .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = frag_spv_size, .pCode = (const uint32_t *)frag_spv };
    CHECK(vkCreateShaderModule(device, &vs, NULL, &vert_module));
    CHECK(vkCreateShaderModule(device, &fs, NULL, &frag_module));
    VkPipelineShaderStageCreateInfo stages[2] = {
        { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = vert_module, .pName = "main" },
        { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = frag_module, .pName = "main" },
    };
    VkVertexInputBindingDescription binding = { 0, 76, VK_VERTEX_INPUT_RATE_VERTEX };
    VkVertexInputAttributeDescription attrs[2] = {
        { 0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0 },
        { 1, 0, VK_FORMAT_R32G32_SFLOAT, 36 },
    };
    VkPipelineVertexInputStateCreateInfo vertex_input = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO, .vertexBindingDescriptionCount = 1, .pVertexBindingDescriptions = &binding, .vertexAttributeDescriptionCount = 2, .pVertexAttributeDescriptions = attrs };
    VkPipelineInputAssemblyStateCreateInfo assembly = { .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST };
    VkViewport viewport = { 0, 0, WIDTH, HEIGHT, 0, 1 };
    VkRect2D scissor = { { 0, 0 }, { WIDTH, HEIGHT } };
    VkPipelineViewportStateCreateInfo viewport_state = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .pViewports = &viewport, .scissorCount = 1, .pScissors = &scissor };
    VkPipelineRasterizationStateCreateInfo raster = { .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .polygonMode = VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE, .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE, .lineWidth = 1.0f };
    VkPipelineMultisampleStateCreateInfo multisample = { .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT };
    VkPipelineDepthStencilStateCreateInfo depth_state = { .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO, .depthTestEnable = VK_TRUE, .depthWriteEnable = VK_TRUE, .depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL };
    VkPipelineColorBlendAttachmentState blend_attachment = { .colorWriteMask = 0xF };
    VkPipelineColorBlendStateCreateInfo blend = { .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1, .pAttachments = &blend_attachment };
    VkGraphicsPipelineCreateInfo pipe_info = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .stageCount = 2, .pStages = stages,
        .pVertexInputState = &vertex_input, .pInputAssemblyState = &assembly,
        .pViewportState = &viewport_state, .pRasterizationState = &raster,
        .pMultisampleState = &multisample, .pDepthStencilState = &depth_state, .pColorBlendState = &blend,
        .layout = pipeline_layout, .renderPass = render_pass,
    };
    VkPipeline pipeline;
    CHECK(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipe_info, NULL, &pipeline));

    uint8_t push_bytes[128];
    memset(push_bytes, 0, sizeof(push_bytes));
    uint64_t bases[4] = { global.address - 0x80000000ull, view.address - 0x80000000ull, instance_buf.address - 0x80000000ull, uniforms.address - 0x80000000ull };
    memcpy(push_bytes + 0, &bases[0], 8);
    memcpy(push_bytes + 8, &bases[1], 8);
    memcpy(push_bytes + 16, &bases[2], 8);
    memcpy(push_bytes + 24, &bases[3], 8);
    uint32_t slot_bounds[2] = { 0, 176 };
    uint64_t zero_address = zeros.address;
    memcpy(push_bytes + 32, &zero_address, 8);
    memcpy(push_bytes + 64, slot_bounds, 8);
    uint64_t frag_base = uniforms.address - 0x80000000ull;
    uint64_t tex_id0 = 1ull | ((uint64_t)metal_format((uint32_t)internal0) << 48);
    uint64_t tex_id1 = 2ull | ((uint64_t)metal_format((uint32_t)internal1) << 48);
    uint32_t sampler_index = 1;
    memcpy(push_bytes + 72, &frag_base, 8);
    memcpy(push_bytes + 80, &tex_id0, 8);
    memcpy(push_bytes + 88, &tex_id1, 8);
    memcpy(push_bytes + 96, &sampler_index, 4);

    VkCommandBufferBeginInfo begin = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    CHECK(vkBeginCommandBuffer(cmd, &begin));
    VkClearValue clears[2];
    clears[0].color = (VkClearColorValue){ .float32 = { 0.45f, 0.62f, 0.78f, 1 } };
    clears[1].depthStencil = (VkClearDepthStencilValue){ 1.0f, 0 };
    VkRenderPassBeginInfo rp_begin = { .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, .renderPass = render_pass, .framebuffer = framebuffer, .renderArea = { { 0, 0 }, { WIDTH, HEIGHT } }, .clearValueCount = 2, .pClearValues = clears };
    vkCmdBeginRenderPass(cmd, &rp_begin, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_layout, 1, 1, &set, 0, NULL);
    vkCmdPushConstants(cmd, pipeline_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 128, push_bytes);
    VkDeviceSize zero = 0;
    vkCmdBindVertexBuffers(cmd, 0, 1, &vertex.buffer, &zero);
    vkCmdBindIndexBuffer(cmd, index.buffer, 0, VK_INDEX_TYPE_UINT16);
    vkCmdDrawIndexed(cmd, index_count, 1, 0, 0, 0);
    vkCmdEndRenderPass(cmd);
    VkBufferImageCopy copy = { .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, .imageExtent = { WIDTH, HEIGHT, 1 } };
    vkCmdCopyImageToBuffer(cmd, color.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.buffer, 1, &copy);
    CHECK(vkEndCommandBuffer(cmd));
    VkSubmitInfo submit = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cmd };
    CHECK(vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE));
    CHECK(vkQueueWaitIdle(queue));

    FILE *out = fopen("vulkan.bgra", "wb");
    fwrite(readback.mapped, 1, WIDTH * HEIGHT * 4, out);
    fclose(out);
    uint32_t lit = 0;
    uint8_t *pixels = readback.mapped;
    for (uint32_t i = 0; i < WIDTH * HEIGHT; i++) {
        if (pixels[i * 4] != 199 || pixels[i * 4 + 1] != 158 || pixels[i * 4 + 2] != 115) lit++;
    }
    printf("vulkan draw vertices %u indices %u lit %u addr %llx\n", vertex_count, index_count, lit, (unsigned long long)vertex.address);
    (void)bounds;
    return lit ? 0 : 3;
}
