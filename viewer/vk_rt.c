#include "vk_rt.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int __android_log_print(int, const char *, const char *, ...);

typedef struct AAssetManager AAssetManager;
typedef struct AAsset AAsset;
extern AAssetManager *AAssetManager_fromJava(JNIEnv *, jobject);
extern AAsset *AAssetManager_open(AAssetManager *, const char *, int);
extern int AAsset_read(AAsset *, void *, size_t);
extern long AAsset_getLength(AAsset *);
extern void AAsset_close(AAsset *);

#define LOG(...) __android_log_print(4, "Horizon", __VA_ARGS__)
#define LOGE(...) __android_log_print(6, "Horizon", __VA_ARGS__)

typedef struct {
    VkBuffer buffer;
    VkDeviceMemory memory;
    VkDeviceAddress address;
    void *mapped;
    VkDeviceSize size, offset;
    int borrowed;
} Buffer;

typedef struct {
    VkImage image;
    VkDeviceMemory memory;
    VkImageView view;
    uint32_t width, height, levels, faces, depth, layers;
    uint8_t kind;
    VkFormat format;
} Image;

typedef struct {
    uint8_t location, source;
    uint16_t format, offset;
} Attr;

typedef struct {
    uint8_t kind, stage, cls, index;
    uint16_t offset, size;
    uint32_t bound;
} Field;

typedef struct {
    uint8_t stage, index, role;
    uint32_t size;
    uint16_t time_offset, anim_offset, frame_offset;
} SlotBuf;

typedef struct {
    char name[96];
    uint16_t stride;
    uint8_t state; /* transparent, additive, no depth test */
    uint16_t target_offset;
    uint8_t attr_count;
    Attr attrs[8];
    uint16_t push_bytes, field_count;
    Field fields[32];
    uint16_t buffer_count;
    SlotBuf buffers[8];
    VkShaderModule vert, frag;
    VkPipeline pipeline, bake_pipeline, cache_pipeline, depth_pipeline;
} Variant;

typedef struct {
    uint16_t id, faces;
    char path[160];
    Image image;
    uint32_t metal;
    int ready;
} Texture;

// Preserve original primitive order. Merge adjacent visible index ranges at draw time.
enum { BLOCK_INDICES = 3 * 512 };
typedef struct { float low[3],high[3]; } MeshBlock;

typedef struct {
    MeshBlock *blocks;
    uint16_t variant;
    char mesh[160];
    uint16_t tex_count;
    uint8_t metal_stage[40];
    uint8_t metal_index[40];
    uint16_t texture_id[40];
    uint16_t uniform_len, time_offset, anim_offset, frame_offset, frame_width, constants_len;
    uint8_t *uniform, *constants;
    float transform[16];
    Buffer vertex, index, uniforms, instance, runtime;
    float center[3], low[3], high[3];
    int bounded;
    int cacheable; // Opaque ark_base without time-varying cloud shadows.
    uint8_t push[4][256];
    uint8_t (*detail_push)[256];
    uint32_t index_count;
    int ready;
} Draw;

typedef struct {
    char name[32];
    uint16_t tex_count, uniform_count;
    uint16_t texture_id[20];
    uint8_t cube[20];
    uint8_t kind[20];
    uint8_t opaque;
    float center[3], placement[16];
    float low[3], high[3];
    int owns_pipeline, fixed_position, full_coverage, covered, culled;
    uint16_t inputs, stride;
    float args[20][4];
    char uniform_name[20][48];
    char mesh[160];
    Buffer vertex, index, frame, args_buf;
    VkDescriptorSet set;
    VkShaderModule vert, frag;
    VkPipeline pipeline;
    uint32_t index_count;
    int ready;
} GraphDraw;

typedef struct {
    uint32_t width, height, image_count;
    VkImageView *views;
    VkFramebuffer *posts;
    Image color, depth, rate; Buffer tiles; int focusX,focusY,tier;
    Image full_rate_map;
    VkFramebuffer full_rate_fb;
    Image terrain[2];
    VkFramebuffer terrain_fb;
    VkFramebuffer scene_fb, direct[8]; VkImage images[8], rendered;
} Eye;

struct VkRuntime {
    VkPhysicalDevice gpu;
    VkDevice device;
    VkQueue queue;
    uint32_t family;
    VkFormat swap_format;
    VkCommandPool pool;
    VkCommandBuffer cmd;
    VkFence fence;
    VkDescriptorSetLayout scene_set_layout, empty_layout, post_set_layout, graph_set_layout;
    VkPipelineLayout scene_layout, post_layout, graph_layout;
    VkDescriptorPool scene_pool, post_pool, graph_pool;
    VkDescriptorSet scene_set, post_set[3];
    VkPipeline interaction_pipeline;
    VkPipelineLayout interaction_layout;
    Interaction interaction;
    Image atlas;
    VkSampler sampler, water_sampler, post_sampler, graph_samplers[16];
    VkRenderPass scene_pass, post_pass;
    VkDescriptorSetLayout input_layout;
    int tile_hdr, mv;
    int stage_half_rate, edge_band, stage_terrain;
    uint32_t stage_frame; // One ordinal for both eyes, base faces and gaze crops.
    int stage_detail;
    int water_prepass;
    uint32_t uniform_frame[2];
    VkQueryPool stage_queries;
    uint32_t stage_query;
    VkRect2D stage_clip; // Optional conservative bounds in the full eye target.
    int stage_output; // Stage records the atlas resolve before submitting each stereo pair.
    int full_rate; // A supersampled eye crop must never inherit coarse shading.
    float left_focus[3];
    VkShaderModule post_vert, post_frag;
    VkPipeline post_pipeline;
    VkRenderPass terrain_pass;
    VkPipeline terrain_pipeline;
    VkPipelineLayout terrain_layout;
    VkDescriptorSet terrain_sets[4];
    VkSampler terrain_sampler;
    int cache_mode, cache_failed, keep_depth;
    int direct; int rates; Buffer global, view, zeros, staging;
    Image dummy2d, dummycube, dummy3d, dummyarray;
    Eye eyes[2];
    Texture *textures;
    uint32_t texture_count;
    Variant *variants;
    uint32_t variant_count;
    Draw *draws;
    uint32_t draw_count;
    GraphDraw *graphs;
    uint32_t graph_count;
    uint32_t graph_order[320], ordered_graphs;
    int logged_graphs;
    uint32_t push_bytes;
    // Stage records the next stereo pair while the GPU reads the previous
    // one. Keep all CPU-written pass data separate, sharing immutable assets.
    unsigned bank;
    VkDeviceSize parameter_stride;
    VkExtent2D uniform_extent[2];
    Buffer parameters;
    float previous_tod[2];
    uint32_t *draw_list, opaque_end, list_end;
    float sort_origin[3];
    int sorted;
    float far_plane;
    int night;
    int loaded;
};

static uint32_t find_memory(VkPhysicalDevice gpu, uint32_t bits, VkMemoryPropertyFlags flags) {
    VkPhysicalDeviceMemoryProperties props;
    vkGetPhysicalDeviceMemoryProperties(gpu, &props);
    for (uint32_t i = 0; i < props.memoryTypeCount; i++) {
        if ((bits & (1u << i)) && (props.memoryTypes[i].propertyFlags & flags) == flags) return i;
    }
    return UINT32_MAX;
}

static int make_buffer(VkRuntime *rt, VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags flags, Buffer *out) {
    memset(out, 0, sizeof(*out));
    if (size < 16) size = 16;
    VkBufferCreateInfo info = { .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = size, .usage = usage, .sharingMode = VK_SHARING_MODE_EXCLUSIVE };
    if (vkCreateBuffer(rt->device, &info, NULL, &out->buffer) != VK_SUCCESS) return 0;
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(rt->device, out->buffer, &req);
    VkMemoryAllocateFlagsInfo flags_info = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO, .flags = (usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT) ? VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT : 0 };
    uint32_t type = find_memory(rt->gpu, req.memoryTypeBits, flags);
    if (type == UINT32_MAX) return 0;
    VkMemoryAllocateInfo alloc = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = flags_info.flags ? &flags_info : NULL, .allocationSize = req.size, .memoryTypeIndex = type };
    if (vkAllocateMemory(rt->device, &alloc, NULL, &out->memory) != VK_SUCCESS) return 0;
    vkBindBufferMemory(rt->device, out->buffer, out->memory, 0);
    out->size = size;
    if (flags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) vkMapMemory(rt->device, out->memory, 0, size, 0, &out->mapped);
    if (usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT) {
        VkBufferDeviceAddressInfo addr = { .sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, .buffer = out->buffer };
        out->address = vkGetBufferDeviceAddress(rt->device, &addr);
    }
    return 1;
}

static void drop_buffer(VkRuntime *rt, Buffer *buf) {
    if (buf->borrowed) { memset(buf,0,sizeof(*buf)); return; }
    if (buf->mapped) vkUnmapMemory(rt->device, buf->memory);
    if (buf->buffer) vkDestroyBuffer(rt->device, buf->buffer, NULL);
    if (buf->memory) vkFreeMemory(rt->device, buf->memory, NULL);
    memset(buf, 0, sizeof(*buf));
}

static int make_image(VkRuntime *rt, uint32_t width, uint32_t height, uint32_t depth, uint32_t levels, uint32_t layers, uint8_t kind, VkFormat format, VkImageUsageFlags usage, VkImageAspectFlags aspect, Image *out) {
    memset(out, 0, sizeof(*out));
    if (depth < 1) depth = 1;
    if (layers < 1) layers = 1;
    VkImageViewType view_type = VK_IMAGE_VIEW_TYPE_2D;
    if (kind == 1) view_type = VK_IMAGE_VIEW_TYPE_CUBE;
    else if (kind == 2) view_type = VK_IMAGE_VIEW_TYPE_3D;
    else if (kind == 3) view_type = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
    VkImageCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .flags = kind == 1 ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0,
        .imageType = kind == 2 ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D,
        .format = format,
        .extent = { width, height, depth },
        .mipLevels = levels,
        .arrayLayers = layers,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    if (vkCreateImage(rt->device, &info, NULL, &out->image) != VK_SUCCESS) return 0;
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(rt->device, out->image, &req);
    uint32_t type = find_memory(rt->gpu, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (type == UINT32_MAX) type = find_memory(rt->gpu, req.memoryTypeBits, 0);
    VkMemoryAllocateInfo alloc = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = req.size, .memoryTypeIndex = type };
    // Tile-local attachments do not need permanent backing between passes.
    // Keep the regular allocation path if lazy heaps are absent or full.
    if (rt->stage_output && (usage & VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT)) {
        uint32_t lazy = find_memory(rt->gpu, req.memoryTypeBits, VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT);
        if (lazy != UINT32_MAX) alloc.memoryTypeIndex = lazy;
    }
    if (vkAllocateMemory(rt->device, &alloc, NULL, &out->memory) != VK_SUCCESS) {
        if (alloc.memoryTypeIndex == type) return 0;
        alloc.memoryTypeIndex = type;
        if (vkAllocateMemory(rt->device, &alloc, NULL, &out->memory) != VK_SUCCESS) return 0;
    }
    if (vkBindImageMemory(rt->device, out->image, out->memory, 0) != VK_SUCCESS) return 0;
    if (alloc.memoryTypeIndex != type)
        LOG("Stage lazy attachment format=%d bytes=%llu",format,(unsigned long long)req.size);
    VkImageViewCreateInfo view = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = out->image,
        .viewType = view_type,
        .format = format,
        .subresourceRange = { aspect, 0, levels, 0, layers },
    };
    if (vkCreateImageView(rt->device, &view, NULL, &out->view) != VK_SUCCESS) return 0;
    out->width = width;
    out->height = height;
    out->depth = depth;
    out->levels = levels;
    out->faces = layers;
    out->layers = layers;
    out->kind = kind;
    out->format = format;
    return 1;
}

static void drop_image(VkRuntime *rt, Image *image) {
    if (image->view) vkDestroyImageView(rt->device, image->view, NULL);
    if (image->image) vkDestroyImage(rt->device, image->image, NULL);
    if (image->memory) vkFreeMemory(rt->device, image->memory, NULL);
    memset(image, 0, sizeof(*image));
}

static void barrier(VkCommandBuffer cmd, VkImage image, VkImageLayout from, VkImageLayout to, VkAccessFlags src, VkAccessFlags dst, VkImageAspectFlags aspect, uint32_t levels, uint32_t faces) {
    VkImageMemoryBarrier b = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .srcAccessMask = src,
        .dstAccessMask = dst,
        .oldLayout = from,
        .newLayout = to,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = image,
        .subresourceRange = { aspect, 0, levels, 0, faces },
    };
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, NULL, 0, NULL, 1, &b);
}

static char pack_root[1024];
JNIEXPORT void JNICALL Java_local_pico_horizon_ViewXR_setPackRoot(JNIEnv *env,jobject owner,jstring root) {
    const char *s=root?(*env)->GetStringUTFChars(env,root,NULL):NULL;
    pack_root[0]=0;
    if(s){
        if(strlen(s)<sizeof(pack_root))strcpy(pack_root,s);
        (*env)->ReleaseStringUTFChars(env,root,s);
    }
}

static uint8_t *read_asset(AAssetManager *manager, const char *path, size_t *size) {
    AAsset *asset = AAssetManager_open(manager, path, 3);
    if (!asset) {
        if(!pack_root[0] || path[0]=='/' || strstr(path,".."))return NULL;
        char full[2048];
        int n=snprintf(full,sizeof(full),"%s/%s",pack_root,path);
        if(n<0 || (size_t)n>=sizeof(full))return NULL;
        FILE *file=fopen(full,"rb");
        if(!file)return NULL;
        long len=fseek(file,0,SEEK_END)==0?ftell(file):-1;
        uint8_t *bytes=len>0 && !fseek(file,0,SEEK_SET)?malloc(len):NULL;
        if(bytes && fread(bytes,1,len,file)!=(size_t)len){free(bytes);bytes=NULL;}
        fclose(file);
        if(bytes)*size=len;
        return bytes;
    }
    long length = AAsset_getLength(asset);
    uint8_t *data = malloc((size_t)length);
    long got = 0;
    while (data && got < length) {
        int n = AAsset_read(asset, data + got, (size_t)(length - got));
        if (n <= 0) break;
        got += n;
    }
    AAsset_close(asset);
    if (!data || got != length) { free(data); return NULL; }
    *size = (size_t)length;
    return data;
}

static VkFormat vk_format(uint32_t internal) {
    if (internal >= 37808 && internal <= 37821) return (VkFormat)(157 + (internal - 37808) * 2);
    if (internal >= 37840 && internal <= 37853) return (VkFormat)(158 + (internal - 37840) * 2);
    if (internal == 34842) return VK_FORMAT_R16G16B16A16_SFLOAT;
    if (internal == 33321) return VK_FORMAT_R8_UNORM;
    if (internal == 33323) return VK_FORMAT_R8G8_UNORM;
    if (internal == 32856) return VK_FORMAT_R8G8B8A8_UNORM;
    return VK_FORMAT_UNDEFINED;
}

static uint32_t metal_format(uint32_t internal) {
    if (internal >= 37840 && internal <= 37853) return 186 + (internal - 37840);
    if (internal >= 37808 && internal <= 37821) return 204 + (internal - 37808);
    if (internal == 34842) return 115;
    if (internal == 33321) return 10;
    if (internal == 33323) return 30;
    if (internal == 32856) return 70;
    return 190;
}

static int submit_wait(VkRuntime *rt) {
    VkSubmitInfo submit = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &rt->cmd };
    if (vkQueueSubmit(rt->queue, 1, &submit, rt->fence) != VK_SUCCESS) return 0;
    if (vkWaitForFences(rt->device, 1, &rt->fence, VK_TRUE, UINT64_MAX) != VK_SUCCESS) return 0;
    vkResetFences(rt->device, 1, &rt->fence);
    return 1;
}

typedef struct {
    Buffer staging;
    VkCommandBuffer cmd;
    VkFence fence;
    size_t used;
    int pending;
} UploadSlot;

typedef struct {
    UploadSlot slots[2];
    unsigned submitted;
    int failed;
} UploadQueue;

static int finish_upload(VkRuntime *rt,UploadSlot *slot){
    if(!slot->pending)return 1;
    if(vkWaitForFences(rt->device,1,&slot->fence,VK_TRUE,UINT64_MAX)!=VK_SUCCESS)return 0;
    slot->pending=0;
    return vkResetFences(rt->device,1,&slot->fence)==VK_SUCCESS;
}

static int flush_upload(VkRuntime *rt,UploadQueue *q){
    UploadSlot *slot=&q->slots[q->submitted%2];
    if(!slot->used)return 1;
    VkSubmitInfo submit={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&slot->cmd};
    if(vkEndCommandBuffer(slot->cmd)!=VK_SUCCESS ||
       vkQueueSubmit(rt->queue,1,&submit,slot->fence)!=VK_SUCCESS)return 0;
    slot->pending=1;
    slot->used=0;
    q->submitted++;
    return 1;
}

// The CPU fills one coherent buffer while the graphics queue drains the other.
// Never overwrite a submitted range until its own fence has completed.
static UploadSlot *reserve_upload(VkRuntime *rt,UploadQueue *q,size_t bytes){
    UploadSlot *slot=&q->slots[q->submitted%2];
    if(slot->used && bytes>slot->staging.size-slot->used){
        if(!flush_upload(rt,q))return NULL;
        slot=&q->slots[q->submitted%2];
    }
    if(slot->used)return slot;
    if(!finish_upload(rt,slot))return NULL;
    if(!slot->cmd){
        VkCommandBufferAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
            .commandPool=rt->pool,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};
        VkFenceCreateInfo fi={.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        if(vkAllocateCommandBuffers(rt->device,&ai,&slot->cmd)!=VK_SUCCESS ||
           vkCreateFence(rt->device,&fi,NULL,&slot->fence)!=VK_SUCCESS)return NULL;
    }
    if(bytes>slot->staging.size){
        drop_buffer(rt,&slot->staging);
        size_t capacity=bytes<(16u<<20)?(16u<<20):bytes;
        if(!make_buffer(rt,capacity,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,&slot->staging)
            || !slot->staging.mapped)return NULL;
    }
    VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    return vkBeginCommandBuffer(slot->cmd,&begin)==VK_SUCCESS?slot:NULL;
}

static int upload_texture(VkRuntime *rt, AAssetManager *manager, Texture *texture,UploadQueue *q) {
    size_t size = 0;
    uint8_t *data = read_asset(manager, texture->path, &size);
    if (!data || size < 64) { free(data); return 0; }
    uint32_t internal, width, height, depth, array, faces, levels, kv;
    memcpy(&internal, data + 28, 4);
    memcpy(&width, data + 36, 4);
    memcpy(&height, data + 40, 4);
    memcpy(&depth, data + 44, 4);
    memcpy(&array, data + 48, 4);
    memcpy(&faces, data + 52, 4);
    memcpy(&levels, data + 56, 4);
    memcpy(&kv, data + 60, 4);
    VkFormat format = vk_format(internal);
    if (format == VK_FORMAT_UNDEFINED || faces < 1 || levels < 1) { free(data); return 0; }
    uint8_t kind = 0;
    uint32_t layers = faces;
    uint32_t image_depth = 1;
    if (depth > 1) { kind = 2; image_depth = depth; layers = 1; }
    else if (array > 1) { kind = 3; layers = array; }
    else if (faces == 6) kind = 1;
    texture->faces = faces == 6 ? 6 : 1;
    if (!make_image(rt, width, height, image_depth, levels, layers, kind, format, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, &texture->image)) { free(data); return 0; }
    size_t cursor = 64u + (size_t)kv;
    size_t payload = 0;
    uint32_t slices = kind == 2 ? 1 : layers;
    uint32_t copies_n = levels * slices;
    VkBufferImageCopy *copies = calloc(copies_n, sizeof(VkBufferImageCopy));
    size_t scan = cursor;
    for (uint32_t level = 0; level < levels; level++) {
        if (scan + 4 > size) { free(copies); free(data); return 0; }
        uint32_t bytes;
        memcpy(&bytes, data + scan, 4);
        uint32_t slice_bytes = (kind == 2 || kind == 3) ? (slices ? bytes / slices : bytes) : bytes;
        if (kind == 0 || kind == 1) slice_bytes = bytes;
        payload += (((size_t)slice_bytes + 15) & ~(size_t)15) * slices;
        scan += 4 + (size_t)bytes * ((kind == 0 || kind == 1) ? faces : 1);
        if (scan > size) { free(copies); free(data); return 0; }
    }
    if(!copies || !payload){free(copies);free(data);return 0;}
    UploadSlot *slot=reserve_upload(rt,q,payload);
    if(!slot){q->failed=1;free(copies);free(data);return 0;}
    size_t written=slot->used;
    slot->used+=payload;
    uint32_t copy = 0;
    for (uint32_t level = 0; level < levels; level++) {
        uint32_t bytes;
        memcpy(&bytes, data + cursor, 4);
        cursor += 4;
        uint32_t mip_w = width >> level ? width >> level : 1;
        uint32_t mip_h = height >> level ? height >> level : 1;
        uint32_t mip_d = image_depth >> level ? image_depth >> level : 1;
        uint32_t slice_bytes = (kind == 2 || kind == 3) ? bytes / slices : bytes;
        for (uint32_t slice = 0; slice < slices; slice++) {
            written = (written + 15) & ~(size_t)15;
            memcpy((uint8_t *)slot->staging.mapped + written, data + cursor, slice_bytes);
            copies[copy++] = (VkBufferImageCopy){
                .bufferOffset = written,
                .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, level, slice, 1 },
                .imageExtent = { mip_w, mip_h, mip_d },
            };
            written += slice_bytes;
            cursor += slice_bytes;
        }
    }
    free(data);
    barrier(slot->cmd, texture->image.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, VK_ACCESS_TRANSFER_WRITE_BIT, VK_IMAGE_ASPECT_COLOR_BIT, levels, layers);
    vkCmdCopyBufferToImage(slot->cmd, slot->staging.buffer, texture->image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, copies_n, copies);
    barrier(slot->cmd, texture->image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_ASPECT_COLOR_BIT, levels, layers);
    free(copies);
    texture->metal = metal_format(internal);
    texture->ready = 1;
    return 1;
}

static int make_dummy(VkRuntime *rt, uint32_t layers, uint8_t kind, Image *image) {
    if (!make_image(rt, 1, 1, 1, 1, layers, kind, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, image)) return 0;
    drop_buffer(rt, &rt->staging);
    if (!make_buffer(rt, 64, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &rt->staging)) return 0;
    memset(rt->staging.mapped, 255, 4 * layers);
    VkBufferImageCopy copies[6];
    for (uint32_t face = 0; face < layers; face++) {
        copies[face] = (VkBufferImageCopy){ .bufferOffset = face * 4, .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, face, 1 }, .imageExtent = { 1, 1, 1 } };
    }
    VkCommandBufferBeginInfo begin = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT };
    vkBeginCommandBuffer(rt->cmd, &begin);
    barrier(rt->cmd, image->image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, VK_ACCESS_TRANSFER_WRITE_BIT, VK_IMAGE_ASPECT_COLOR_BIT, 1, layers);
    vkCmdCopyBufferToImage(rt->cmd, rt->staging.buffer, image->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, layers, copies);
    barrier(rt->cmd, image->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_ASPECT_COLOR_BIT, 1, layers);
    vkEndCommandBuffer(rt->cmd);
    return submit_wait(rt);
}

void vk_interaction(VkRuntime *rt,const Interaction *frame){rt->interaction=*frame;}

int vk_panel_upload(VkRuntime *rt, JNIEnv *env, jbyteArray rgba) {
    const int bytes=480*120*4;
    if (!rt->interaction_pipeline || !rgba || (*env)->GetArrayLength(env,rgba)!=bytes) return 0;
    if(!rt->atlas.image){
        if(!make_image(rt,480,120,1,1,1,0,VK_FORMAT_R8G8B8A8_SRGB,VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT,&rt->atlas))return 0;
        VkDescriptorImageInfo info={rt->post_sampler,rt->atlas.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkWriteDescriptorSet write={.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=rt->post_set[2],.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.pImageInfo=&info};
        vkUpdateDescriptorSets(rt->device,1,&write,0,NULL);
    }
    VkImage image=rt->atlas.image;
    drop_buffer(rt,&rt->staging);
    if (!make_buffer(rt,bytes,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                     VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,&rt->staging)) return 0;
    (*env)->GetByteArrayRegion(env,rgba,0,bytes,rt->staging.mapped);
    VkBufferImageCopy copy={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={480,120,1}};
    VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    if (vkBeginCommandBuffer(rt->cmd,&begin)!=VK_SUCCESS) return 0;
    barrier(rt->cmd,image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_IMAGE_ASPECT_COLOR_BIT,1,1);
    vkCmdCopyBufferToImage(rt->cmd,rt->staging.buffer,image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
    barrier(rt->cmd,image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,VK_IMAGE_ASPECT_COLOR_BIT,1,1);
    return vkEndCommandBuffer(rt->cmd)==VK_SUCCESS && submit_wait(rt);
}

static VkShaderModule load_module(VkRuntime *rt, AAssetManager *manager, const char *path) {
    size_t size = 0;
    uint8_t *data = read_asset(manager, path, &size);
    if (!data || size < 4 || (size & 3)) { free(data); return VK_NULL_HANDLE; }
    VkShaderModuleCreateInfo info = { .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = size, .pCode = (const uint32_t *)data };
    VkShaderModule module = VK_NULL_HANDLE;
    vkCreateShaderModule(rt->device, &info, NULL, &module);
    free(data);
    return module;
}

static uint8_t read_u8(const uint8_t **p) { uint8_t v = **p; *p += 1; return v; }
static uint16_t read_u16(const uint8_t **p) { uint16_t v; memcpy(&v, *p, 2); *p += 2; return v; }
static uint32_t read_u32(const uint8_t **p) { uint32_t v; memcpy(&v, *p, 4); *p += 4; return v; }
static void read_str(const uint8_t **p, char *out, size_t cap) {
    uint16_t n = read_u16(p);
    size_t copy = n < cap - 1 ? n : cap - 1;
    memcpy(out, *p, copy);
    out[copy] = 0;
    *p += n;
}

static Buffer *slot_buffer(VkRuntime *rt, Draw *draw, Variant *variant, uint8_t stage, uint8_t index, uint32_t size) {
    for (uint16_t b = 0; b < variant->buffer_count; b++) {
        if (variant->buffers[b].stage != stage || variant->buffers[b].index != index) continue;
        if (variant->buffers[b].role == 2) return &rt->global;
        if (variant->buffers[b].role == 3) return &rt->view;
        if (variant->buffers[b].role == 4) return &draw->instance;
        if (variant->buffers[b].role == 1) return &draw->runtime;
        return &draw->uniforms;
    }
    if (size == 32) return &rt->global;
    if (size == 176) return &rt->view;
    if (size == 112 || size == 108) return &draw->instance;
    return &draw->uniforms;
}

static uint64_t guest(VkDeviceAddress address) { return address - 0x80000000ull; }

static Texture *find_texture(VkRuntime *rt, uint16_t id) {
    for (uint32_t i = 0; i < rt->texture_count; i++) if (rt->textures[i].id == id) return &rt->textures[i];
    return NULL;
}

static int create_pipeline(VkRuntime *rt, Variant *variant) {
    VkPipelineShaderStageCreateInfo stages[2] = {
        { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = variant->vert, .pName = "main" },
        { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = variant->frag, .pName = "main" },
    };
    VkVertexInputBindingDescription binding = { 0, variant->stride, VK_VERTEX_INPUT_RATE_VERTEX };
    VkVertexInputAttributeDescription attrs[8];
    for (uint8_t i = 0; i < variant->attr_count; i++) {
        attrs[i] = (VkVertexInputAttributeDescription){ variant->attrs[i].location, 0, (VkFormat)variant->attrs[i].format, variant->attrs[i].offset };
    }
    VkPipelineVertexInputStateCreateInfo vertex_input = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO, .vertexBindingDescriptionCount = 1, .pVertexBindingDescriptions = &binding, .vertexAttributeDescriptionCount = variant->attr_count, .pVertexAttributeDescriptions = attrs };
    VkPipelineInputAssemblyStateCreateInfo assembly = { .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST };
    VkPipelineViewportStateCreateInfo viewport = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1 };
    VkPipelineRasterizationStateCreateInfo raster = { .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .polygonMode = VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE, .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE, .lineWidth = 1.0f };
    VkPipelineMultisampleStateCreateInfo multisample = { .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT };
    const int sky = !strncmp(variant->name, "ark_skydome", 11);
    VkPipelineDepthStencilStateCreateInfo depth = { .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = !sky && !(variant->state & 4), .depthWriteEnable = !sky && !(variant->state & 1),
        .depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL };
    // The Stage sky is background only. Draw it against untouched depth,
    // after opaque surfaces and before all blended layers.
    if(rt->stage_output && sky && !(variant->state&1)){
        depth.depthTestEnable=VK_TRUE;
        depth.depthCompareOp=VK_COMPARE_OP_EQUAL;
    }
    VkPipelineColorBlendAttachmentState blend_attachment = { .colorWriteMask = 0xF,
        .blendEnable = variant->state & 1, .srcColorBlendFactor = VK_BLEND_FACTOR_ONE,
        .dstColorBlendFactor = (variant->state & 2) ? VK_BLEND_FACTOR_ONE : VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE, .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA };
    VkPipelineColorBlendStateCreateInfo blend = { .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1, .pAttachments = &blend_attachment };
    VkDynamicState dynamic_states[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dynamic = { .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = 2, .pDynamicStates = dynamic_states };
    VkGraphicsPipelineCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .stageCount = 2, .pStages = stages,
        .pVertexInputState = &vertex_input, .pInputAssemblyState = &assembly,
        .pViewportState = &viewport, .pRasterizationState = &raster,
        .pMultisampleState = &multisample, .pDepthStencilState = &depth, .pColorBlendState = &blend,
        .pDynamicState = &dynamic, .layout = rt->scene_layout, .renderPass = rt->scene_pass,
    };
    if(rt->direct)blend_attachment.colorWriteMask=7; // Preserve the immersion alpha from the clear.
    VkPipelineFragmentShadingRateStateCreateInfoKHR rate={VK_STRUCTURE_TYPE_PIPELINE_FRAGMENT_SHADING_RATE_STATE_CREATE_INFO_KHR,info.pNext,{1,1},{VK_FRAGMENT_SHADING_RATE_COMBINER_OP_KEEP_KHR,VK_FRAGMENT_SHADING_RATE_COMBINER_OP_REPLACE_KHR}};
    // Evaluate animated normals and specular reflections per pixel, even outside gaze.
    int water=!strncmp(variant->name,"ark_water",9);
    int foliage=!strncmp(variant->name,"ark_tree",8) || !strncmp(variant->name,"ark_vegetation",14);
    if (water || (rt->stage_output && foliage))
        rate.combinerOps[1] = VK_FRAGMENT_SHADING_RATE_COMBINER_OP_KEEP_KHR;
    if(rt->rates)info.pNext=&rate;
    if(vkCreateGraphicsPipelines(rt->device,VK_NULL_HANDLE,1,&info,NULL,&variant->pipeline)!=VK_SUCCESS)return 0;
    if(rt->stage_output && !variant->state && water){
        // Opaque water has no discard, sample mask or fragment depth output.
        // Run the identical displacement vertex shader without color writes.
        VkGraphicsPipelineCreateInfo pre=info;
        pre.stageCount=1;
        blend_attachment.colorWriteMask=0;
        if(vkCreateGraphicsPipelines(rt->device,VK_NULL_HANDLE,1,&pre,NULL,&variant->depth_pipeline)!=VK_SUCCESS)
            variant->depth_pipeline=VK_NULL_HANDLE;
        else rt->water_prepass=1;
        blend_attachment.colorWriteMask=15;
    }
    // The single-subpass cache pass is not compatible with the two-subpass scene.
    if(rt->tile_hdr && rt->terrain_pass && !variant->state && !strncmp(variant->name,"ark_base_",9)){
        // Stage redraws terrain directly into this frame's depth buffer.
        // OpenXR retains its independent single-subpass terrain bake.
        info.renderPass=rt->stage_output?rt->scene_pass:rt->terrain_pass;
        if(rt->stage_output)rate.combinerOps[1]=VK_FRAGMENT_SHADING_RATE_COMBINER_OP_KEEP_KHR;
        if(vkCreateGraphicsPipelines(rt->device,VK_NULL_HANDLE,1,&info,NULL,&variant->bake_pipeline)!=VK_SUCCESS)
            rt->cache_failed=1;
        // Stage live terrain stays on the scene pass. Cache bakes need the
        // independent colour+depth pass so a later frame can reuse them.
        if(rt->stage_output && variant->bake_pipeline){
            info.renderPass=rt->terrain_pass;
            // Match the live material's shading rate on the same HD map.
            rate.combinerOps[1]=VK_FRAGMENT_SHADING_RATE_COMBINER_OP_REPLACE_KHR;
            if(vkCreateGraphicsPipelines(rt->device,VK_NULL_HANDLE,1,&info,NULL,&variant->cache_pipeline)!=VK_SUCCESS)
                rt->cache_failed=1;
        }
    }
    return 1;
}

static int create_post_pipeline(VkRuntime *rt,AAssetManager *manager) {
    VkPipelineShaderStageCreateInfo stages[2] = {
        { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = rt->post_vert, .pName = "main" },
        { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = rt->post_frag, .pName = "main" },
    };
    VkPipelineVertexInputStateCreateInfo vertex_input = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
    VkPipelineInputAssemblyStateCreateInfo assembly = { .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST };
    VkPipelineViewportStateCreateInfo viewport = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1 };
    VkPipelineRasterizationStateCreateInfo raster = { .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .cullMode = VK_CULL_MODE_NONE, .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE, .lineWidth = 1.0f };
    VkPipelineMultisampleStateCreateInfo multisample = { .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT };
    VkPipelineDepthStencilStateCreateInfo depth = { .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO };
    VkPipelineColorBlendAttachmentState blend_attachment = { .blendEnable = VK_TRUE, .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA, .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA, .colorBlendOp = VK_BLEND_OP_ADD, .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE, .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA, .alphaBlendOp = VK_BLEND_OP_ADD, .colorWriteMask = 0xF };
    VkPipelineColorBlendStateCreateInfo blend = { .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1, .pAttachments = &blend_attachment };
    VkDynamicState dynamic_states[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dynamic = { .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = 2, .pDynamicStates = dynamic_states };
    VkGraphicsPipelineCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .stageCount = 2, .pStages = stages,
        .pVertexInputState = &vertex_input, .pInputAssemblyState = &assembly,
        .pViewportState = &viewport, .pRasterizationState = &raster,
        .pMultisampleState = &multisample, .pDepthStencilState = &depth, .pColorBlendState = &blend,
        .pDynamicState = &dynamic, .layout = rt->post_layout, .renderPass = rt->post_pass,
    };
    if(rt->tile_hdr){
        info.renderPass=rt->scene_pass;
        info.subpass=1;
    }
    if(vkCreateGraphicsPipelines(rt->device,VK_NULL_HANDLE,1,&info,NULL,&rt->post_pipeline)!=VK_SUCCESS)return 0;
    info.subpass=0;
    VkPushConstantRange push={VK_SHADER_STAGE_VERTEX_BIT,0,128};
    VkPipelineLayoutCreateInfo layout={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&rt->post_set_layout,.pushConstantRangeCount=1,.pPushConstantRanges=&push};
    if(vkCreatePipelineLayout(rt->device,&layout,NULL,&rt->interaction_layout)!=VK_SUCCESS)return 0;
    stages[0].module=load_module(rt,manager,rt->mv?"vk/mv/interaction.vert.spv":"vk/interaction.vert.spv");
    stages[1].module=load_module(rt,manager,"vk/interaction.frag.spv");
    info.layout=rt->interaction_layout;
    info.renderPass=rt->scene_pass;
    depth.depthTestEnable=depth.depthWriteEnable=VK_TRUE;
    depth.depthCompareOp=rt->draw_count?VK_COMPARE_OP_LESS_OR_EQUAL:VK_COMPARE_OP_GREATER_OR_EQUAL;
    blend_attachment.blendEnable=VK_FALSE;
    int ok=stages[0].module && stages[1].module &&
        vkCreateGraphicsPipelines(rt->device,VK_NULL_HANDLE,1,&info,NULL,&rt->interaction_pipeline)==VK_SUCCESS;
    for(int i=0;i<2;i++)if(stages[i].module)vkDestroyShaderModule(rt->device,stages[i].module,NULL);
    if(rt->terrain_pass && rt->draw_count && !rt->graph_count){
        VkDescriptorSetLayout layouts[2]={rt->post_set_layout,rt->post_set_layout};
        layout.setLayoutCount=2;
        layout.pSetLayouts=layouts;
        layout.pushConstantRangeCount=0;
        stages[0].module=rt->post_vert;
        stages[1].module=load_module(rt,manager,"vk/static_layer.frag.spv");
        if(stages[1].module){
            if(vkCreatePipelineLayout(rt->device,&layout,NULL,&rt->terrain_layout)==VK_SUCCESS){
                info.layout=rt->terrain_layout;
                if(vkCreateGraphicsPipelines(rt->device,VK_NULL_HANDLE,1,&info,NULL,&rt->terrain_pipeline)!=VK_SUCCESS)
                    rt->cache_failed=1;
            }
            vkDestroyShaderModule(rt->device,stages[1].module,NULL);
        }
    }
    return ok;
}

#include "rate26.h"
#ifdef HORIZON_STAGE_BACKEND
static int stage_keep_depth;
void vk_stage_keep_depth(int keep){ stage_keep_depth=keep; }
#endif

int vk_runtime_create(VkRuntime **out, VkPhysicalDevice gpu, VkDevice device, VkQueue queue, uint32_t family, VkFormat swap_format, int rates, int stereo) {
    VkRuntime *rt = calloc(1, sizeof(*rt));
    if (!rt) return 0;
#ifdef HORIZON_STAGE_BACKEND
    rt->keep_depth=stage_keep_depth;
#endif
    rt->mv=stereo; rt->rates=rates; rt->gpu = gpu;
    rt->device = device;
    rt->queue = queue;
    rt->family = family;
    rt->swap_format = swap_format; rt->direct=0; LOG("direct sRGB %d",rt->direct);
    VkCommandPoolCreateInfo pool_info = { .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, .queueFamilyIndex = family };
    if (vkCreateCommandPool(device, &pool_info, NULL, &rt->pool) != VK_SUCCESS) return 0;
    VkCommandBufferAllocateInfo cmd_info = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = rt->pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1 };
    if (vkAllocateCommandBuffers(device, &cmd_info, &rt->cmd) != VK_SUCCESS) return 0;
    VkFenceCreateInfo fence_info = { .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
    if (vkCreateFence(device, &fence_info, NULL, &rt->fence) != VK_SUCCESS) return 0;

    uint32_t sampled = 128, samplers = 8;
    VkDescriptorSetLayoutBinding bindings[7];
    VkDescriptorBindingFlags binding_flags[7];
    uint32_t counts[7] = { sampled, sampled, samplers, samplers, samplers, sampled, sampled };
    VkDescriptorType types[7] = {
        VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_DESCRIPTOR_TYPE_SAMPLER,
        VK_DESCRIPTOR_TYPE_SAMPLER, VK_DESCRIPTOR_TYPE_SAMPLER, VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER,
    };
    for (uint32_t i = 0; i < 7; i++) {
        bindings[i] = (VkDescriptorSetLayoutBinding){ .binding = i, .descriptorType = types[i], .descriptorCount = counts[i], .stageFlags = VK_SHADER_STAGE_ALL };
        binding_flags[i] = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT;
    }
    VkDescriptorSetLayoutBindingFlagsCreateInfo binding_flags_info = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO, .bindingCount = 7, .pBindingFlags = binding_flags };
    VkDescriptorSetLayoutCreateInfo set_layout_info = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .pNext = &binding_flags_info, .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT, .bindingCount = 7, .pBindings = bindings };
    if (vkCreateDescriptorSetLayout(device, &set_layout_info, NULL, &rt->scene_set_layout) != VK_SUCCESS) return 0;
    VkDescriptorSetLayoutCreateInfo empty_info = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };
    if (vkCreateDescriptorSetLayout(device, &empty_info, NULL, &rt->empty_layout) != VK_SUCCESS) return 0;
    VkDescriptorSetLayout layouts[2] = { rt->empty_layout, rt->scene_set_layout };
    rt->push_bytes = 256;
    VkPushConstantRange push = { .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, .offset = 0, .size = rt->push_bytes };
    VkPipelineLayoutCreateInfo layout_info = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 2, .pSetLayouts = layouts, .pushConstantRangeCount = 1, .pPushConstantRanges = &push };
    if (vkCreatePipelineLayout(device, &layout_info, NULL, &rt->scene_layout) != VK_SUCCESS) return 0;

    VkDescriptorSetLayoutBinding post_binding = { .binding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT };
    VkDescriptorSetLayoutCreateInfo post_layout_info = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 1, .pBindings = &post_binding };
    if (vkCreateDescriptorSetLayout(device, &post_layout_info, NULL, &rt->post_set_layout) != VK_SUCCESS) return 0;
    rt->tile_hdr=rates && !rt->direct;
    if(rt->tile_hdr){
        post_binding.descriptorType=VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT;
        if(vkCreateDescriptorSetLayout(device,&post_layout_info,NULL,&rt->input_layout)!=VK_SUCCESS)return 0;
    }
    VkDescriptorSetLayout source_layout=rt->tile_hdr?rt->input_layout:rt->post_set_layout;
    VkPushConstantRange post_push = { .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT, .offset = 0, .size = 12 };
    VkPipelineLayoutCreateInfo post_pipe = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &rt->post_set_layout, .pushConstantRangeCount = 1, .pPushConstantRanges = &post_push };
    post_pipe.pSetLayouts=&source_layout;
    if (vkCreatePipelineLayout(device, &post_pipe, NULL, &rt->post_layout) != VK_SUCCESS) return 0;

    VkDescriptorPoolSize pool_sizes[5] = {
        { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, sampled },
        { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, sampled },
        { VK_DESCRIPTOR_TYPE_SAMPLER, samplers * 3 },
        { VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, sampled },
        { VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER, sampled },
    };
    VkDescriptorPoolCreateInfo pool_ci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT, .maxSets = 1, .poolSizeCount = 5, .pPoolSizes = pool_sizes };
    if (vkCreateDescriptorPool(device, &pool_ci, NULL, &rt->scene_pool) != VK_SUCCESS) return 0;
    VkDescriptorSetAllocateInfo set_ai = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = rt->scene_pool, .descriptorSetCount = 1, .pSetLayouts = &rt->scene_set_layout };
    if (vkAllocateDescriptorSets(device, &set_ai, &rt->scene_set) != VK_SUCCESS) return 0;
    VkDescriptorPoolSize post_size[] = {{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,7},{VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT,2}};
    VkDescriptorPoolCreateInfo post_pool = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 7, .poolSizeCount = 2, .pPoolSizes = post_size };
    if (vkCreateDescriptorPool(device, &post_pool, NULL, &rt->post_pool) != VK_SUCCESS) return 0;
    VkDescriptorSetLayout post_layouts[3] = { source_layout, source_layout, rt->post_set_layout };
    VkDescriptorSetAllocateInfo post_ai = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = rt->post_pool, .descriptorSetCount = 3, .pSetLayouts = post_layouts };
    if (vkAllocateDescriptorSets(device, &post_ai, rt->post_set) != VK_SUCCESS) return 0;

    VkSamplerCreateInfo sampler_info = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_LINEAR, .minFilter = VK_FILTER_LINEAR, .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT, .addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT, .addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT,
        .maxLod = 16.0f,
    };
    VkPhysicalDeviceFeatures caps; vkGetPhysicalDeviceFeatures(gpu,&caps);
    sampler_info.anisotropyEnable=caps.samplerAnisotropy;
    sampler_info.maxAnisotropy=2;
    if (vkCreateSampler(device, &sampler_info, NULL, &rt->sampler) != VK_SUCCESS) return 0;
#ifdef HORIZON_STAGE_BACKEND
    // Addressing modes must not silently reduce oblique texture quality.
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(gpu,&props);
    sampler_info.maxAnisotropy=caps.samplerAnisotropy?props.limits.maxSamplerAnisotropy:1.f;
#endif
    const VkSamplerAddressMode modes[] = { VK_SAMPLER_ADDRESS_MODE_REPEAT,
        VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT,
        VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER };
    for (unsigned address=1; address<16; ++address) {
        VkSamplerCreateInfo info = sampler_info;
        info.addressModeU = modes[address & 3];
        info.addressModeV = modes[address >> 2];
        info.borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
        if (vkCreateSampler(device, &info, NULL, &rt->graph_samplers[address]) != VK_SUCCESS) return 0;
    }
    // Bound the cost of repeated animated water samples.
    if(sampler_info.maxAnisotropy>4.f)sampler_info.maxAnisotropy=4.f;
    if(vkCreateSampler(device,&sampler_info,NULL,&rt->water_sampler)!=VK_SUCCESS)return 0;
    sampler_info.anisotropyEnable=VK_FALSE;
    sampler_info.addressModeU = sampler_info.addressModeV = sampler_info.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    if (vkCreateSampler(device, &sampler_info, NULL, &rt->post_sampler) != VK_SUCCESS) return 0;

    uint32_t view_mask = rt->mv?3:1;
    VkAttachmentDescription scene_attachments[2] = {
        { .format = VK_FORMAT_R16G16B16A16_SFLOAT, .samples = VK_SAMPLE_COUNT_1_BIT, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_STORE, .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED, .finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL },
        { .format = VK_FORMAT_D32_SFLOAT, .samples = VK_SAMPLE_COUNT_1_BIT, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_STORE, .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED, .finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL },
    };
    // Scene, graphs and UI share depth within one pass; post only samples color.
    // Diagnostic captures keep depth so a missing region can be blamed on coverage.
    if(!rt->keep_depth)scene_attachments[1].storeOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
    if(rt->direct)scene_attachments[0].finalLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    VkAttachmentReference color_ref = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
    VkAttachmentReference depth_ref = { 1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };
    VkSubpassDescription subpass = { .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS, .colorAttachmentCount = 1, .pColorAttachments = &color_ref, .pDepthStencilAttachment = &depth_ref };
    VkRenderPassMultiviewCreateInfo mv = { .sType = VK_STRUCTURE_TYPE_RENDER_PASS_MULTIVIEW_CREATE_INFO, .subpassCount = 1, .pViewMasks = &view_mask };
    VkRenderPassCreateInfo scene_rp = { .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, .pNext = &mv, .attachmentCount = 2, .pAttachments = scene_attachments, .subpassCount = 1, .pSubpasses = &subpass };
    if (rates ? !rate_pass(device,scene_attachments,view_mask,rt->tile_hdr?swap_format:VK_FORMAT_UNDEFINED,&rt->scene_pass) : vkCreateRenderPass(device, &scene_rp, NULL, &rt->scene_pass) != VK_SUCCESS) return 0;
    LOG("tile HDR %d",rt->tile_hdr);
    if(rates && !rt->direct){
        scene_attachments[1].storeOp=VK_ATTACHMENT_STORE_OP_STORE;
        scene_attachments[1].finalLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        if(!rate_pass(device,scene_attachments,1,VK_FORMAT_UNDEFINED,&rt->terrain_pass))rt->cache_failed=1;
    }
    VkAttachmentDescription post_attachment = { .format = swap_format, .samples = VK_SAMPLE_COUNT_1_BIT, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_STORE, .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE, .initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, .finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
    VkAttachmentReference post_ref = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
    VkSubpassDescription post_sub = { .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS, .colorAttachmentCount = 1, .pColorAttachments = &post_ref };
    VkRenderPassCreateInfo post_rp = { .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, .attachmentCount = 1, .pAttachments = &post_attachment, .subpassCount = 1, .pSubpasses = &post_sub };
    if (!rt->tile_hdr && vkCreateRenderPass(device, &post_rp, NULL, &rt->post_pass) != VK_SUCCESS) return 0;
    VkDescriptorSetLayoutBinding graph_bindings[22];
    graph_bindings[0] = (VkDescriptorSetLayoutBinding){ .binding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT };
    graph_bindings[1] = (VkDescriptorSetLayoutBinding){ .binding = 1, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT };
    for (uint32_t i = 2; i < 22; i++) graph_bindings[i] = (VkDescriptorSetLayoutBinding){ .binding = i, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT };
    VkDescriptorSetLayoutCreateInfo graph_set = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 22, .pBindings = graph_bindings };
    if (vkCreateDescriptorSetLayout(device, &graph_set, NULL, &rt->graph_set_layout) != VK_SUCCESS) return 0;
    VkPipelineLayoutCreateInfo graph_pipe = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &rt->graph_set_layout };
    if (vkCreatePipelineLayout(device, &graph_pipe, NULL, &rt->graph_layout) != VK_SUCCESS) return 0;
    VkDescriptorPoolSize graph_sizes[3] = { {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,320}, { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 640 }, { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 6400 } };
    VkDescriptorPoolCreateInfo graph_pool = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 320, .poolSizeCount = 3, .pPoolSizes = graph_sizes };
    if (vkCreateDescriptorPool(device, &graph_pool, NULL, &rt->graph_pool) != VK_SUCCESS) return 0;
    rt->far_plane = 4000.0f;

    VkBufferUsageFlags addr = VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    VkMemoryPropertyFlags host = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    if (!make_buffer(rt, 512, addr, host, &rt->global)) return 0;
    if (!make_buffer(rt, 1024, addr, host, &rt->view)) return 0;
    if (!make_buffer(rt, 64, addr, host, &rt->zeros)) return 0;
    memset(rt->global.mapped, 0, 512);
    memset(rt->view.mapped, 0, 1024);
    memset(rt->zeros.mapped, 0, 64);
    *out = rt;
    return 1;
}

static void destroy_eye(VkRuntime *rt, Eye *eye) {
    if (eye->posts) {
        for (uint32_t i = 0; i < eye->image_count; i++) if (eye->posts[i]) vkDestroyFramebuffer(rt->device, eye->posts[i], NULL);
        free(eye->posts);
    }
    for(int i=0;i<8;i++){
        if(eye->direct[i])vkDestroyFramebuffer(rt->device,eye->direct[i],NULL);
    }
    if (eye->views) {
        for (uint32_t i = 0; i < eye->image_count; i++) if (eye->views[i]) vkDestroyImageView(rt->device, eye->views[i], NULL);
        free(eye->views);
    }
    if(eye->terrain_fb)vkDestroyFramebuffer(rt->device,eye->terrain_fb,NULL);
    for(int i=0;i<2;i++)drop_image(rt,&eye->terrain[i]);
    if (eye->scene_fb) vkDestroyFramebuffer(rt->device, eye->scene_fb, NULL);
    if(eye->full_rate_fb)vkDestroyFramebuffer(rt->device,eye->full_rate_fb,NULL);
    drop_image(rt,&eye->full_rate_map);
    drop_image(rt, &eye->color);
    drop_image(rt, &eye->depth); drop_image(rt,&eye->rate); drop_buffer(rt,&eye->tiles);
    memset(eye, 0, sizeof(*eye));
}

int vk_runtime_resize(VkRuntime *rt, int eye, uint32_t width, uint32_t height, uint32_t image_count, const VkImage *images) {
    Eye *dst = &rt->eyes[eye];
    destroy_eye(rt, dst);
    dst->width = width;
    dst->height = height;
    dst->image_count = image_count;
    dst->views = calloc(image_count, sizeof(VkImageView));
    dst->posts = calloc(image_count, sizeof(VkFramebuffer));
    VkImageUsageFlags hdr_usage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
        (rt->tile_hdr ? VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT : VK_IMAGE_USAGE_SAMPLED_BIT);
    if (!rt->direct && !make_image(rt, width, height, 1, 1, rt->mv?2:1, rt->mv?3:0, VK_FORMAT_R16G16B16A16_SFLOAT, hdr_usage, VK_IMAGE_ASPECT_COLOR_BIT, &dst->color)) return 0;
    VkImageUsageFlags depth_usage=VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    if(rt->keep_depth)depth_usage|=VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    else if(rt->stage_output && rt->tile_hdr)depth_usage|=VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT;
    if (!make_image(rt, width, height, 1, 1, rt->mv?2:1, rt->mv?3:0, VK_FORMAT_D32_SFLOAT, depth_usage, VK_IMAGE_ASPECT_DEPTH_BIT, &dst->depth)) return 0;
    if(rt->rates&&!rate_image(rt,dst))return 0;
    VkImageView scene_views[4] = { dst->color.view, dst->depth.view,dst->rate.view };
    VkFramebufferCreateInfo scene_fb = { .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, .renderPass = rt->scene_pass, .attachmentCount = rt->rates?3:2, .pAttachments = scene_views, .width = width, .height = height, .layers = 1 };
    if (!rt->direct && !rt->tile_hdr && vkCreateFramebuffer(rt->device, &scene_fb, NULL, &dst->scene_fb) != VK_SUCCESS) return 0;
    for (uint32_t i = 0; i < image_count; i++) {
        VkImageViewCreateInfo view = { .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = images[i], .viewType = rt->mv?VK_IMAGE_VIEW_TYPE_2D_ARRAY:VK_IMAGE_VIEW_TYPE_2D, .format = rt->swap_format, .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, rt->mv?2:1 } };
        if (vkCreateImageView(rt->device, &view, NULL, &dst->views[i]) != VK_SUCCESS) return 0;
        dst->images[i]=images[i];
        if(rt->tile_hdr){
            scene_views[3]=dst->views[i];
            scene_fb.attachmentCount=4;
            if(vkCreateFramebuffer(rt->device,&scene_fb,NULL,&dst->posts[i])!=VK_SUCCESS)return 0;
            // HD uses the last output, including when diagnostics split it
            // from the base. Keep its shading pattern identical in both modes.
            if(rt->stage_output && i+1==image_count &&
               make_image(rt,dst->rate.width,dst->rate.height,1,1,rt->mv?2:1,rt->mv?3:0,
                          VK_FORMAT_R8_UINT,VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_FRAGMENT_SHADING_RATE_ATTACHMENT_BIT_KHR,
                          VK_IMAGE_ASPECT_COLOR_BIT,&dst->full_rate_map)){
                scene_views[2]=dst->full_rate_map.view;
                if(vkCreateFramebuffer(rt->device,&scene_fb,NULL,&dst->full_rate_fb)!=VK_SUCCESS)
                    dst->full_rate_fb=VK_NULL_HANDLE;
            }
            continue;
        }
        if(rt->direct){
            scene_views[0]=dst->views[i];
            if(vkCreateFramebuffer(rt->device,&scene_fb,NULL,&dst->direct[i])!=VK_SUCCESS)return 0;
            continue;
        }
        VkFramebufferCreateInfo fb = { .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, .renderPass = rt->post_pass, .attachmentCount = 1, .pAttachments = &dst->views[i], .width = width, .height = height, .layers = 1 };
        if (vkCreateFramebuffer(rt->device, &fb, NULL, &dst->posts[i]) != VK_SUCCESS) return 0;
    }
    if(rt->direct)return 1;
    VkDescriptorImageInfo info = { .sampler = rt->post_sampler, .imageView = dst->color.view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkWriteDescriptorSet write = { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = rt->post_set[eye], .dstBinding = 0, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &info };
    if(rt->tile_hdr)write.descriptorType=VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT;
    vkUpdateDescriptorSets(rt->device, 1, &write, 0, NULL);
    return 1;
}

static const uint8_t *mesh_extra(const uint8_t *mesh, size_t mesh_size, uint32_t vertices, uint32_t indices, const char *name, uint32_t width) {
    size_t base = 8 + (size_t)vertices * 32 + (size_t)indices * 2;
    if (mesh_size < base + 8 || memcmp(mesh + base, "HZMX", 4)) return NULL;
    uint32_t count;
    memcpy(&count, mesh + base + 4, 4);
    const uint8_t *p = mesh + base + 8;
    const uint8_t *end = mesh + mesh_size;
    for (uint32_t i = 0; i < count && p + 2 <= end; i++) {
        uint16_t n;
        memcpy(&n, p, 2);
        p += 2;
        if (p + n + 4 > end) return NULL;
        int match = n == strlen(name) && !memcmp(p, name, n);
        p += n;
        uint32_t bytes;
        memcpy(&bytes, p, 4);
        p += 4;
        if (p + bytes > end) return NULL;
        if (match && bytes == vertices * width) return p;
        p += bytes;
    }
    return NULL;
}

static int pack_mesh(VkRuntime *rt, Draw *draw, Variant *variant, const uint8_t *mesh, size_t mesh_size) {
    if (mesh_size < 8) return 0;
    uint32_t vertices, indices;
    memcpy(&vertices, mesh, 4);
    memcpy(&indices, mesh + 4, 4);
    size_t need = 8 + (size_t)vertices * 32 + (size_t)indices * 2;
    if (mesh_size < need) return 0;
    const uint8_t *positions = mesh + 8;
    const uint8_t *normals = positions + vertices * 12;
    const uint8_t *uv = normals + vertices * 12;
    const uint8_t *index = uv + vertices * 8;
    const uint8_t *uv3 = mesh_extra(mesh, mesh_size, vertices, indices, "vertexUV3", 8);
    const uint8_t *uv4 = mesh_extra(mesh, mesh_size, vertices, indices, "vertexUV4", 8);
    const uint8_t *uv2 = mesh_extra(mesh, mesh_size, vertices, indices, "vertexUV2", 8);
    const uint8_t *uv1 = mesh_extra(mesh, mesh_size, vertices, indices, "vertexUV1", 8);
    const uint8_t *tangent = mesh_extra(mesh, mesh_size, vertices, indices, "vertexTangent", 12);
    const uint8_t *color = mesh_extra(mesh, mesh_size, vertices, indices, "vertexColor", 16);
    VkDeviceSize vertex_bytes = (VkDeviceSize)vertices * variant->stride;
    if (!make_buffer(rt, vertex_bytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &draw->vertex)) return 0;
    if (!make_buffer(rt, (VkDeviceSize)indices * 2, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &draw->index)) return 0;
    memset(draw->vertex.mapped, 0, (size_t)vertex_bytes);
    int rain = !strncmp(variant->name, "ark_rain", 8);
    // Expanded rain triangles must share a phase even when indices are permuted.
    if (rain) {
        if (indices != vertices || indices % 3) return 0;
        // AIR adds particleID.x * period before fmod. Integer IDs all have
        // zero phase. Rotate each mesh's low-discrepancy sequence independently.
        uint32_t seed = 2166136261u;
        for (const unsigned char *c=(const unsigned char *)draw->mesh; *c; ++c)
            seed = (seed ^ *c) * 16777619u;
        seed ^= seed >> 16;
        seed *= 0x7feb352du;
        seed ^= seed >> 15;
        for (uint32_t i = 0; i < indices; i++) {
            uint16_t id;
            memcpy(&id, index + i * 2, 2);
            if (id >= vertices) return 0;
            uint32_t drop = i / 3;
            // Midpoints are exact in float16, including near the wrap boundary.
            uint32_t bin = (seed + drop * 0x9e3779b9u) >> 22;
            float phase = ((float)bin + 0.5f) / 1024.0f;
            float particle[3] = { phase, 0.0f, 0.0f };
            for (uint8_t a = 0; a < variant->attr_count; a++) {
                Attr *attr = &variant->attrs[a];
                if (attr->source == 5)
                    memcpy((uint8_t *)draw->vertex.mapped + (size_t)id * variant->stride + attr->offset, particle, sizeof(particle));
            }
        }
    }
    for (uint32_t v = 0; v < vertices; v++) {
        uint8_t *dst = (uint8_t *)draw->vertex.mapped + (size_t)v * variant->stride;
        for (uint8_t a = 0; a < variant->attr_count; a++) {
            Attr *attr = &variant->attrs[a];
            if (attr->source == 0) memcpy(dst + attr->offset, positions + v * 12, 12);
            else if (attr->source == 1) memcpy(dst + attr->offset, normals + v * 12, 12);
            else if (attr->source == 2) memcpy(dst + attr->offset, uv + v * 8, 8);
            else if (attr->source == 3) {
                memcpy(dst + attr->offset, positions + v * 12, 12);
                float one = 1.0f;
                memcpy(dst + attr->offset + 12, &one, 4);
            } else if (attr->source == 5 && !rain) {
                memcpy(dst + attr->offset, uv + v * 8, 8);
            } else if (attr->source == 6 && tangent) memcpy(dst + attr->offset, tangent + v * 12, 12);
            else if (attr->source == 7 && uv1) memcpy(dst + attr->offset, uv1 + v * 8, 8);
            else if (attr->source == 10) memcpy(dst + attr->offset, (uv3 ? uv3 : uv) + v * 8, 8);
            else if (attr->source == 11) memcpy(dst + attr->offset, (uv4 ? uv4 : uv) + v * 8, 8);
            else if (attr->source == 9 && uv2) memcpy(dst + attr->offset, uv2 + v * 8, 8);
            else if (attr->source == 8 && color) memcpy(dst + attr->offset, color + v * 16, 16);
        }
        for (int axis = 0; axis < 3; axis++) {
            float value;
            memcpy(&value, positions + v * 12 + axis * 4, 4);
            draw->center[axis] += value;
            if(!v||value<draw->low[axis])draw->low[axis]=value;
            if(!v||value>draw->high[axis])draw->high[axis]=value;
            float extent = value < 0 ? -value : value;
            if (extent + 8.0f > rt->far_plane) rt->far_plane = extent + 8.0f;
        }
    }
    // Restrict rejection to static world-space geometry. Animated cards,
    // billboards, displaced water and skydomes can exceed their source bounds.
    static const float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    draw->bounded=vertices && !memcmp(draw->transform,identity,64) &&
        (!strncmp(variant->name,"ark_base",8)||!strncmp(variant->name,"ark_treeAnimated",16));
    if (vertices) for (int axis = 0; axis < 3; axis++) draw->center[axis] /= vertices;
    memcpy(draw->index.mapped, index, (size_t)indices * 2);
    draw->index_count = indices;
    if(rt->stage_output && !rt->mv && draw->bounded && indices>=4*BLOCK_INDICES){
        draw->blocks=calloc((indices-1)/BLOCK_INDICES+1,sizeof(MeshBlock));
        if(draw->blocks)for(uint32_t i=0;i<indices;i++){
            MeshBlock *b=&draw->blocks[i/BLOCK_INDICES];
            uint16_t id;
            memcpy(&id,index+2*i,2);
            if(id>=vertices)return 0;
            for(int a=0;a<3;a++){
                float v;
                memcpy(&v,positions+12*id+4*a,4);
                if(i%BLOCK_INDICES==0 || v<b->low[a])b->low[a]=v;
                if(i%BLOCK_INDICES==0 || v>b->high[a])b->high[a]=v;
            }
        }
    }
    return 1;
}

// Parameter data shares a lifetime and the same host-coherent memory.
// 256 covers Vulkan's maximum required uniform-buffer offset alignment.
// Plan with no allocation, then bind the identical layout to one mapping.
static void parameter_slice(Buffer *pool, VkDeviceSize *cursor, Buffer *dst, VkDeviceSize size) {
    VkDeviceSize start = (*cursor + 255) & ~(VkDeviceSize)255;
    if (size < 16) size = 16;
    *cursor = start + size;
    if (!pool) return;
    *dst = (Buffer){ .buffer=pool->buffer, .mapped=(uint8_t*)pool->mapped+start,
        .address=pool->address+start, .size=size, .offset=start, .borrowed=1 };
}

static VkDeviceSize layout_parameters(VkRuntime *rt, Buffer *pool) {
    VkDeviceSize cursor=0;
    for(uint32_t i=0;i<rt->draw_count;i++){
        Draw *d=&rt->draws[i];
        Variant *v=&rt->variants[d->variant];
        uint32_t size=d->uniform_len;
        for(uint16_t b=0;b<v->buffer_count;b++)
            if(!v->buffers[b].role && v->buffers[b].size>size)size=v->buffers[b].size;
        parameter_slice(pool,&cursor,&d->uniforms,size);
        parameter_slice(pool,&cursor,&d->instance,112);
        parameter_slice(pool,&cursor,&d->runtime,1224);
    }
    for(uint32_t i=0;i<rt->graph_count;i++){
        GraphDraw *g=&rt->graphs[i];
        parameter_slice(pool,&cursor,&g->frame,512);
        parameter_slice(pool,&cursor,&g->args_buf,16u*g->uniform_count);
    }
    return cursor;
}

static int load_graphs(VkRuntime *rt, AAssetManager *manager, const char *scene);
static void fill_push(VkRuntime *rt, Draw *draw, Variant *variant, uint8_t *push,int eye,uint32_t samplerIndex);

int vk_runtime_load(VkRuntime *rt, JNIEnv *env, jobject assets, const char *scene, int night) {
    AAssetManager *manager = AAssetManager_fromJava(env, assets);
    if (!manager) return 0;
    rt->night = night;
    rt->far_plane = 4000.0f;
    if (!make_dummy(rt, 1, 0, &rt->dummy2d) || !make_dummy(rt, 6, 1, &rt->dummycube) || !make_dummy(rt, 1, 2, &rt->dummy3d) || !make_dummy(rt, 1, 3, &rt->dummyarray)) { LOGE("dummy texture failed"); return 0; }
    char pack_path[96];
    pack_path[0] = 0;
    strcat(pack_path, "vk/");
    strcat(pack_path, scene);
    strcat(pack_path, "/draws.bin");
    size_t pack_size = 0;
    uint8_t *pack = read_asset(manager, pack_path, &pack_size);
    if (!pack || pack_size < 20 || memcmp(pack, "HZVK", 4)) { LOGE("missing %s", pack_path); free(pack); return 0; }
    const uint8_t *p = pack + 4;
    uint32_t version = read_u32(&p);
    if (version != 7) { LOGE("unsupported pack %u", version); free(pack); return 0; }
    rt->variant_count = read_u32(&p);
    rt->draw_count = read_u32(&p);
    rt->texture_count = read_u32(&p);
    rt->textures = calloc(rt->texture_count ? rt->texture_count : 1, sizeof(Texture));
    rt->variants = calloc(rt->variant_count ? rt->variant_count : 1, sizeof(Variant));
    rt->draws = calloc(rt->draw_count ? rt->draw_count : 1, sizeof(Draw));
    for (uint32_t i = 0; i < rt->texture_count; i++) {
        rt->textures[i].id = read_u16(&p);
        rt->textures[i].faces = read_u16(&p);
        read_str(&p, rt->textures[i].path, sizeof(rt->textures[i].path));
    }
    uint32_t max_push = 128;
    for (uint32_t i = 0; i < rt->variant_count; i++) {
        Variant *variant = &rt->variants[i];
        read_str(&p, variant->name, sizeof(variant->name));
        variant->state = read_u8(&p);
        variant->target_offset = read_u16(&p);
        variant->stride = read_u16(&p);
        variant->attr_count = read_u8(&p);
        for (uint8_t a = 0; a < variant->attr_count; a++) {
            variant->attrs[a].location = read_u8(&p);
            variant->attrs[a].source = read_u8(&p);
            variant->attrs[a].format = read_u16(&p);
            variant->attrs[a].offset = read_u16(&p);
        }
        variant->push_bytes = read_u16(&p);
        variant->field_count = read_u16(&p);
        if (variant->push_bytes > max_push) max_push = variant->push_bytes;
        for (uint16_t f = 0; f < variant->field_count; f++) {
            variant->fields[f].kind = read_u8(&p);
            variant->fields[f].stage = read_u8(&p);
            variant->fields[f].cls = read_u8(&p);
            variant->fields[f].index = read_u8(&p);
            variant->fields[f].offset = read_u16(&p);
            variant->fields[f].size = read_u16(&p);
            variant->fields[f].bound = read_u32(&p);
        }
        variant->buffer_count = read_u16(&p);
        for (uint16_t b = 0; b < variant->buffer_count; b++) {
            variant->buffers[b].stage = read_u8(&p);
            variant->buffers[b].index = read_u8(&p);
            variant->buffers[b].role = read_u8(&p);
            variant->buffers[b].size = read_u32(&p);
            variant->buffers[b].time_offset = read_u16(&p);
            variant->buffers[b].anim_offset = read_u16(&p);
            variant->buffers[b].frame_offset = read_u16(&p);
        }
        char path[160];
        path[0] = 0; strcat(path, "vk/spirv/"); strcat(path, variant->name); strcat(path, ".vert.spv");
        variant->vert = load_module(rt, manager, path);
        path[0] = 0; strcat(path, "vk/spirv/"); strcat(path, variant->name); strcat(path, ".frag.spv");
        if (night && !strncmp(variant->name, "ark_skydome", 11)) {
            char adapted[256] = "vk/";
            strcat(adapted, scene); strcat(adapted, "/night/");
            strcat(adapted, variant->name); strcat(adapted, ".frag.spv");
            variant->frag = load_module(rt, manager, adapted);
            if (variant->frag) LOG("linear sky adaptation %s", variant->name);
        }
        int day_only=!strncmp(variant->name,"ark_water",9) || !strncmp(variant->name,"ark_tree",8) ||
                     !strncmp(variant->name,"ark_vegetation",14);
        if(rt->stage_output && ((!night && day_only) || !strncmp(variant->name,"ark_base_",9))){
            char specialized[160];
            snprintf(specialized,sizeof(specialized),"vk/%s/%s.frag.spv",night?"night":"day",variant->name);
            variant->frag=load_module(rt,manager,specialized);
        }
        if (!variant->frag) variant->frag = load_module(rt, manager, path);
        if (!variant->vert || !variant->frag || !create_pipeline(rt, variant)) { LOGE("pipeline %s", variant->name); free(pack); return 0; }
    }
    if (max_push > rt->push_bytes) LOGE("push %u exceeds layout", max_push);
    for (uint32_t i = 0; i < rt->draw_count; i++) {
        Draw *draw = &rt->draws[i];
        draw->variant = read_u16(&p);
        read_str(&p, draw->mesh, sizeof(draw->mesh));
        draw->tex_count = read_u16(&p);
        for (uint16_t t = 0; t < draw->tex_count; t++) {
            uint8_t stage = read_u8(&p);
            uint8_t index = read_u8(&p);
            uint16_t texture_id = read_u16(&p);
            if (t < 40) {
                draw->metal_stage[t] = stage;
                draw->metal_index[t] = index;
                draw->texture_id[t] = texture_id;
            }
        }
        draw->uniform_len = read_u16(&p);
        draw->time_offset = read_u16(&p);
        draw->anim_offset = read_u16(&p);
        draw->frame_offset = read_u16(&p);
        draw->frame_width = read_u16(&p);
        draw->uniform = malloc(draw->uniform_len);
        memcpy(draw->uniform, p, draw->uniform_len);
        p += draw->uniform_len;
        if (read_u8(&p)) {
            if (night) memcpy(draw->uniform, p, draw->uniform_len);
            p += draw->uniform_len;
        }
        draw->constants_len = read_u16(&p);
        draw->constants = malloc(draw->constants_len ? draw->constants_len : 1);
        memcpy(draw->constants, p, draw->constants_len);
        p += draw->constants_len;
        memcpy(draw->transform, p, 64);
        p += 64;
    }
    if (version >= 2 && (size_t)(p - pack) + 4 <= pack_size) {
        rt->graph_count = read_u32(&p);
        rt->graphs = calloc(rt->graph_count ? rt->graph_count : 1, sizeof(GraphDraw));
        for (uint32_t i = 0; i < rt->graph_count; i++) {
            GraphDraw *graph = &rt->graphs[i];
            read_str(&p, graph->name, sizeof(graph->name));
            read_str(&p, graph->mesh, sizeof(graph->mesh));
            graph->tex_count = read_u16(&p);
            for (uint16_t t = 0; t < graph->tex_count && t < 20; t++) {
                char tex_name[64];
                read_str(&p, tex_name, sizeof(tex_name));
                graph->kind[t] = version >= 4 ? read_u8(&p) : (strstr(tex_name, "Cube") || strstr(tex_name, "cubemap") ? 1 : 0);
                graph->texture_id[t] = read_u16(&p);
                graph->cube[t] = (graph->kind[t] & 3) == 1;
            }
            for (uint16_t t = 20; t < graph->tex_count; t++) {
                char skip[64];
                read_str(&p, skip, sizeof(skip));
                if (version >= 4) read_u8(&p);
                read_u16(&p);
            }
            graph->opaque = version >= 4 ? read_u8(&p) : 0;
            graph->uniform_count = read_u16(&p);
            for (uint16_t u = 0; u < graph->uniform_count && u < 20; u++) {
                read_str(&p, graph->uniform_name[u], sizeof(graph->uniform_name[u]));
                memcpy(graph->args[u], p, 16);
                p += 16;
            }
            for (uint16_t u = 20; u < graph->uniform_count; u++) {
                char skip[48];
                read_str(&p, skip, sizeof(skip));
                p += 16;
            }
            memcpy(graph->placement, p, sizeof(graph->placement));
            p += 64;
        }
    }
    free(pack);
    uint32_t uploaded = 0;
    UploadQueue uploads={0};
    for (uint32_t i = 0; i < rt->texture_count && !uploads.failed; i++) {
        if (upload_texture(rt, manager, &rt->textures[i],&uploads)) uploaded++;
        else LOGE("texture %s", rt->textures[i].path);
    }
    if(!uploads.failed && !flush_upload(rt,&uploads))uploads.failed=1;
    for(int i=0;i<2;i++){
        UploadSlot *slot=&uploads.slots[i];
        if(!finish_upload(rt,slot)){
            vkDeviceWaitIdle(rt->device);
            uploads.failed=1;
        }
        if(slot->cmd)vkFreeCommandBuffers(rt->device,rt->pool,1,&slot->cmd);
        if(slot->fence)vkDestroyFence(rt->device,slot->fence,NULL);
        drop_buffer(rt,&slot->staging);
    }
    if(uploads.failed){LOGE("texture upload submission failed");return 0;}
    LOG("texture uploads %u in %u batches",uploaded,uploads.submitted);
    VkDescriptorImageInfo sampler_info = { .sampler = rt->sampler };
    VkWriteDescriptorSet sampler_write = { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = rt->scene_set, .dstBinding = 2, .dstArrayElement = 1, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER, .pImageInfo = &sampler_info };
    vkUpdateDescriptorSets(rt->device, 1, &sampler_write, 0, NULL);
    sampler_info.sampler=rt->water_sampler;
    sampler_write.dstArrayElement=2;
    vkUpdateDescriptorSets(rt->device, 1, &sampler_write, 0, NULL);
    const unsigned modeIndices[]={5,15,10};
    for(unsigned j=0;j<3;j++){
        sampler_info.sampler=rt->graph_samplers[modeIndices[j]];
        sampler_write.dstArrayElement=3+j;
        vkUpdateDescriptorSets(rt->device,1,&sampler_write,0,NULL);
    }
    for (uint32_t i = 0; i < rt->texture_count; i++) {
        Texture *texture = &rt->textures[i];
        VkDescriptorImageInfo info = { .imageView = texture->ready ? texture->image.view : (texture->faces == 6 ? rt->dummycube.view : rt->dummy2d.view), .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
        uint32_t element = texture->id + 1;
        if (element >= 128) continue;
        VkWriteDescriptorSet write = { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = rt->scene_set, .dstBinding = 0, .dstArrayElement = element, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .pImageInfo = &info };
        vkUpdateDescriptorSets(rt->device, 1, &write, 0, NULL);
    }
    VkDescriptorImageInfo dummy2d = { .imageView = rt->dummy2d.view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkDescriptorImageInfo dummycube = { .imageView = rt->dummycube.view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkWriteDescriptorSet dummy_writes[2] = {
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = rt->scene_set, .dstBinding = 0, .dstArrayElement = 0, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .pImageInfo = &dummy2d },
        { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = rt->scene_set, .dstBinding = 0, .dstArrayElement = 127, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .pImageInfo = &dummycube },
    };
    vkUpdateDescriptorSets(rt->device, 2, dummy_writes, 0, NULL);

    VkMemoryPropertyFlags host = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    VkBufferUsageFlags addr = VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    VkDeviceSize bytes=layout_parameters(rt,NULL);
    if(bytes){
        if(rt->stage_output)rt->parameter_stride=(bytes+255)&~(VkDeviceSize)255;
        if(!make_buffer(rt,bytes+rt->parameter_stride,addr|VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,host,&rt->parameters)
           || !rt->parameters.mapped || !rt->parameters.address)return 0;
        layout_parameters(rt,&rt->parameters);
        LOG("scene parameters %u slices, %llu bytes",3*rt->draw_count+2*rt->graph_count,(unsigned long long)bytes);
    }
    uint32_t ready = 0;
    for (uint32_t i = 0; i < rt->draw_count; i++) {
        Draw *draw = &rt->draws[i];
        Variant *variant = &rt->variants[draw->variant];
        size_t mesh_size = 0;
        uint8_t *mesh = read_asset(manager, draw->mesh, &mesh_size);
        if (!mesh || !pack_mesh(rt, draw, variant, mesh, mesh_size)) { free(mesh); LOGE("mesh %s", draw->mesh); continue; }
        free(mesh);
        memset(draw->uniforms.mapped, 0, draw->uniforms.size);
        memcpy(draw->uniforms.mapped, draw->uniform, draw->uniform_len);
        memset(draw->runtime.mapped, 0, draw->runtime.size);
        if (draw->constants_len) memcpy(draw->runtime.mapped, draw->constants, draw->constants_len < draw->runtime.size ? draw->constants_len : draw->runtime.size);
        memset(draw->instance.mapped, 0, 112);
        memcpy(draw->instance.mapped, draw->transform, 64);
        memcpy((uint8_t *)draw->instance.mapped + 64, draw->transform, 48);
        // Only buffer contents change per frame. Device addresses and texture
        // bindings are fixed for this scene; the two eyes have different bases.
        if(rt->parameter_stride)memcpy((uint8_t*)draw->uniforms.mapped+rt->parameter_stride,
                                        draw->uniforms.mapped,draw->uniforms.size);
        int water=!strncmp(variant->name,"ark_water",9);
        if(rt->stage_output && water)draw->detail_push=malloc(sizeof(draw->push));
        // Slot 1 is the device-max sampler. If the optional second copy
        // cannot be allocated, preserve detail quality on both passes.
        uint32_t samplerIndex=water && (!rt->stage_output || draw->detail_push)?2:1;
        for(int eye=0;eye<(rt->stage_output?4:2);eye++){
            fill_push(rt,draw,variant,draw->push[eye],eye,samplerIndex);
            if(draw->detail_push)fill_push(rt,draw,variant,draw->detail_push[eye],eye,1);
        }
        draw->ready = 1;
        ready++;
    }
    {
        uint32_t cached=0, dynamic=0, clouds=0;
        for(uint32_t i=0;i<rt->draw_count;i++){
            Draw *draw=&rt->draws[i];
            Variant *variant=&rt->variants[draw->variant];
            uint64_t cloud=0;
            if(draw->constants_len>=448) memcpy(&cloud, draw->constants+440, 8);
            draw->cacheable=draw->ready && draw->bounded && !variant->state &&
                (!rt->stage_output || (draw->anim_offset==0xffff && draw->frame_offset==0xffff)) &&
                !strncmp(variant->name,"ark_base_",9) && !cloud;
            if(draw->cacheable) cached++;
            else if(draw->ready) dynamic++;
            if(cloud) clouds++;
        }
        LOG("scene layers static=%u dynamic=%u cloud=%u", cached, dynamic, clouds);
    }
    // Keep stable source order within dome, opaque and transparent groups.
    // The second half holds the shared transparent order, never the cull result.
    rt->draw_list=calloc(ready?2u*ready:1,sizeof(uint32_t));
    if(!rt->draw_list)return 0;
    for(int group=0;group<3;group++){
        for(uint32_t i=0;i<rt->draw_count;i++){
            Draw *d=&rt->draws[i];
            Variant *v=&rt->variants[d->variant];
            int kind=(v->state&1)?2:(!strncmp(v->name,"ark_skydome",11)?0:1);
            if(rt->stage_output && kind<2)kind=1-kind;
            if(d->ready && group==kind)rt->draw_list[rt->list_end++]=i;
        }
        if(group==1)rt->opaque_end=rt->list_end;
    }
    load_graphs(rt, manager, scene);
    rt->post_vert = load_module(rt, manager, "vk/post.vert.spv");
    rt->post_frag = load_module(rt, manager, rt->tile_hdr?"vk/post_tile.frag.spv":"vk/post.frag.spv");
    if (!rt->post_vert || !rt->post_frag || !create_post_pipeline(rt,manager)) { LOGE("post pipeline"); return 0; }
    rt->loaded = 1;
    LOG("vulkan scene %s draws %u/%u textures %u/%u night %d", scene, ready, rt->draw_count, uploaded, rt->texture_count, night);
    return 1;
}

static void fill_push(VkRuntime *rt, Draw *draw, Variant *variant, uint8_t *push,int eye,uint32_t samplerIndex) {
    memset(push, 0, rt->push_bytes);
    for (uint16_t i = 0; i < variant->field_count; i++) {
        Field *field = &variant->fields[i];
        if (field->offset + field->size > rt->push_bytes) continue;
        if (field->kind == 4) {
            uint64_t zero = rt->zeros.address;
            memcpy(push + field->offset, &zero, 8);
        } else if (field->kind == 5) {
            uint32_t bounds[2] = { 0, 176 };
            for (uint16_t b = 0; b < variant->buffer_count; b++) {
                if (variant->buffers[b].stage == field->stage && variant->buffers[b].index == field->index) bounds[1] = variant->buffers[b].size;
            }
            memcpy(push + field->offset, bounds, 8);
        } else if (field->kind == 6) {
            uint32_t sampler = samplerIndex;
            if (field->index>=3 && field->index<=5) sampler=field->index;
            memcpy(push + field->offset, &sampler, 4);
        } else if (field->kind == 1 && field->cls == 0) {
            uint32_t size = 16;
            for (uint16_t b = 0; b < variant->buffer_count; b++) {
                if (variant->buffers[b].stage == field->stage && variant->buffers[b].index == field->index) size = variant->buffers[b].size;
            }
            Buffer *buffer = slot_buffer(rt, draw, variant, field->stage, field->index, size);
            VkDeviceSize offset=0;
            if(buffer==&rt->view)offset=256*eye;
            else if(buffer==&rt->global)offset=256*(eye/2);
            else if(buffer==&draw->uniforms)offset=rt->parameter_stride*(eye/2);
            uint64_t base = guest(buffer->address+offset);
            memcpy(push + field->offset, &base, 8);
        } else if (field->kind == 1 && field->cls == 1) {
            uint64_t id = 0;
            for (uint16_t t = 0; t < draw->tex_count && t < 40; t++) {
                if (draw->metal_stage[t] != field->stage || draw->metal_index[t] != field->index) continue;
                Texture *texture = find_texture(rt, draw->texture_id[t]);
                uint32_t element = texture && texture->ready ? texture->id + 1 : (texture && texture->faces == 6 ? 127 : 0);
                uint32_t metal = texture && texture->ready ? texture->metal : 71;
                id = (uint64_t)element | ((uint64_t)metal << 48);
            }
            memcpy(push + field->offset, &id, 8);
        } else if (field->kind == 1 && field->cls == 2) {
            memcpy(push + field->offset, &samplerIndex, 4);
        }
    }
}

static const uint8_t graph_width[12]={12,12,8,16,16,16,16,16,16,12,8,8};
static int create_graph_pipeline_depth(VkRuntime *rt, GraphDraw *graph, int depth_write);

static int create_graph_pipeline(VkRuntime *rt, GraphDraw *graph) {
    return create_graph_pipeline_depth(rt, graph, graph->opaque);
}

static int create_graph_pipeline_depth(VkRuntime *rt, GraphDraw *graph, int depth_write) {
    VkPipelineShaderStageCreateInfo stages[2] = {
        { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = graph->vert, .pName = "main" },
        { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = graph->frag, .pName = "main" },
    };
    VkVertexInputBindingDescription binding = { 0, 0, VK_VERTEX_INPUT_RATE_VERTEX };
    VkVertexInputAttributeDescription attrs[12] = {
        { 0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0 },
        { 1, 0, VK_FORMAT_R32G32B32_SFLOAT, 12 },
        { 2, 0, VK_FORMAT_R32G32_SFLOAT, 24 },
        { 3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 32 },
        { 4, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 48 },
        { 5, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 64 },
        { 6, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 80 },
        { 7, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 96 },
        { 8, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 112 },
        { 9, 0, VK_FORMAT_R32G32B32_SFLOAT, 128 },
        { 10, 0, VK_FORMAT_R32G32_SFLOAT, 140 },
        { 11, 0, VK_FORMAT_R32G32_SFLOAT, 148 },
    };
    uint32_t used=0;
    for(int i=0;i<12;i++)if(graph->inputs & (1u<<i)){
        attrs[used]=attrs[i];
        attrs[used++].offset=binding.stride;
        binding.stride+=graph_width[i];
    }
    graph->stride=binding.stride;
    VkPipelineVertexInputStateCreateInfo vertex_input = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO, .vertexBindingDescriptionCount = 1, .pVertexBindingDescriptions = &binding, .vertexAttributeDescriptionCount = used, .pVertexAttributeDescriptions = attrs };
    VkPipelineInputAssemblyStateCreateInfo assembly = { .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST };
    VkPipelineViewportStateCreateInfo viewport = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1 };
    VkPipelineRasterizationStateCreateInfo raster = { .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .polygonMode = VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE, .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE, .lineWidth = 1.0f };
    VkPipelineMultisampleStateCreateInfo multisample = { .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT };
    VkPipelineDepthStencilStateCreateInfo depth = { .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO, .depthTestEnable = VK_TRUE, .depthWriteEnable = depth_write ? VK_TRUE : VK_FALSE, .depthCompareOp = rt->draw_count ? VK_COMPARE_OP_LESS_OR_EQUAL : VK_COMPARE_OP_GREATER_OR_EQUAL };
    VkPipelineColorBlendAttachmentState blend_attachment = { .blendEnable = depth_write ? VK_FALSE : VK_TRUE, .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA, .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA, .colorBlendOp = VK_BLEND_OP_ADD, .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE, .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA, .alphaBlendOp = VK_BLEND_OP_ADD, .colorWriteMask = 0xF };
    VkPipelineColorBlendStateCreateInfo blend = { .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1, .pAttachments = &blend_attachment };
    VkDynamicState dynamic_states[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dynamic = { .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = 2, .pDynamicStates = dynamic_states };
    VkGraphicsPipelineCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .stageCount = 2, .pStages = stages,
        .pVertexInputState = &vertex_input, .pInputAssemblyState = &assembly,
        .pViewportState = &viewport, .pRasterizationState = &raster,
        .pMultisampleState = &multisample, .pDepthStencilState = &depth, .pColorBlendState = &blend,
        .pDynamicState = &dynamic, .layout = rt->graph_layout, .renderPass = rt->scene_pass,
    };
    if(rt->direct)blend_attachment.colorWriteMask=7; // Preserve the immersion alpha from the clear.
    VkPipelineFragmentShadingRateStateCreateInfoKHR rate={VK_STRUCTURE_TYPE_PIPELINE_FRAGMENT_SHADING_RATE_STATE_CREATE_INFO_KHR,info.pNext,{1,1},{VK_FRAGMENT_SHADING_RATE_COMBINER_OP_KEEP_KHR,VK_FRAGMENT_SHADING_RATE_COMBINER_OP_REPLACE_KHR}};
    if(rt->rates)info.pNext=&rate;
    return vkCreateGraphicsPipelines(rt->device, VK_NULL_HANDLE, 1, &info, NULL, &graph->pipeline) == VK_SUCCESS;
}

// Only the compiler's undisplaced position path admits object-space culling.
// Unknown/missing sources must still render normally.
static int fixed_graph(AAssetManager *manager,const char *scene,const char *name){
    char path[192];
    snprintf(path,sizeof(path),"vk/graphs/%s/%s/graph.vert",scene,name);
    size_t size=0;
    uint8_t *src=read_asset(manager,path,&size);
    static const char tail[]="vec3 offset = vec3(0.0);\n    v_world = in_pos + offset;\n    gl_Position = frame.view_proj * vec4(v_world, 1.0);\n}";
    while(size && (src[size-1]=='\n' || src[size-1]=='\r'))size--;
    int fixed=size>=sizeof(tail)-1 && !memcmp(src+size-(sizeof(tail)-1),tail,sizeof(tail)-1);
    free(src);
    return fixed;
}

static int full_coverage(AAssetManager *manager,const char *scene,const char *name){
    char path[192];
    snprintf(path,sizeof(path),"vk/graphs/%s/%s/graph.frag",scene,name);
    size_t size=0;
    uint8_t *src=read_asset(manager,path,&size);
    if(!src || !size){free(src);return 0;}
    char *text=realloc(src,size+1);
    if(!text){free(src);return 0;}
    text[size]=0;
    int ok=!strstr(text,"discard") && !strstr(text,"gl_FragDepth") &&
        !strstr(text,"gl_SampleMask") && !strstr(text,"demote") && !strstr(text,"terminateInvocation");
    free(text);
    return ok;
}

static int graph_program(VkRuntime *rt,AAssetManager *manager,const char *scene,uint32_t index){
    GraphDraw *g=&rt->graphs[index];
    for(uint32_t j=0;j<index;j++){
        GraphDraw *prev=&rt->graphs[j];
        if(prev->pipeline && prev->opaque==g->opaque && !strcmp(prev->name,g->name)){
            g->pipeline=prev->pipeline;
            g->fixed_position=prev->fixed_position;
            g->full_coverage=prev->full_coverage;
            g->inputs=prev->inputs;
            g->stride=prev->stride;
            return 1;
        }
    }
    char path[192];
    snprintf(path,sizeof(path),"vk/graphs/%s/%s/graph.inputs",scene,g->name);
    size_t bytes=0;
    uint8_t *mask=read_asset(manager,path,&bytes);
    // Older packs omit reflection data. Always keep position for bounds.
    g->inputs=mask && bytes==2 && mask[1]<16 ? (mask[0]|(mask[1]<<8)|1) : 0xfff;
    free(mask);
    snprintf(path,sizeof(path),rt->mv?"vk/mv/%s/%s/graph.vert.spv":"vk/graphs/%s/%s/graph.vert.spv",scene,g->name);
    g->vert=load_module(rt,manager,path);
    snprintf(path,sizeof(path),rt->mv?"vk/mv/%s/%s/graph.frag.spv":"vk/graphs/%s/%s/graph.frag.spv",scene,g->name);
    g->frag=load_module(rt,manager,path);
    if(!g->vert || !g->frag || !create_graph_pipeline(rt,g))return 0;
    g->owns_pipeline=1;
    g->fixed_position=fixed_graph(manager,scene,g->name);
    g->full_coverage=g->opaque && g->fixed_position && full_coverage(manager,scene,g->name);
    return 1;
}

static int load_graphs(VkRuntime *rt, AAssetManager *manager, const char *scene) {
    VkMemoryPropertyFlags host = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    uint32_t ready = 0;
    for (uint32_t i = 0; i < rt->graph_count; i++) {
        GraphDraw *graph = &rt->graphs[i];
        if (!graph_program(rt,manager,scene,i)) { LOGE("graph pipeline %s", graph->name); continue; }
        size_t mesh_size = 0;
        uint8_t *mesh = read_asset(manager, graph->mesh, &mesh_size);
        if (!mesh || mesh_size < 8) { free(mesh); continue; }
        uint32_t vertices, indices;
        memcpy(&vertices, mesh, 4);
        memcpy(&indices, mesh + 4, 4);
        if (mesh_size < 8 + (size_t)vertices * 32 + (size_t)indices * 2) { free(mesh); continue; }
        if (!make_buffer(rt, (VkDeviceSize)vertices * graph->stride, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, host, &graph->vertex)) { free(mesh); continue; }
        if (!make_buffer(rt, (VkDeviceSize)indices * 2, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, host, &graph->index)) { free(mesh); continue; }
        const uint8_t *positions = mesh + 8;
        const uint8_t *normals = positions + vertices * 12;
        const uint8_t *uv = normals + vertices * 12;
        const uint8_t *uv1 = mesh_extra(mesh, mesh_size, vertices, indices, "uv1", 16);
        const uint8_t *uv2 = mesh_extra(mesh, mesh_size, vertices, indices, "uv2", 16);
        const uint8_t *uv3 = mesh_extra(mesh, mesh_size, vertices, indices, "uv3", 16);
        const uint8_t *uv4 = mesh_extra(mesh, mesh_size, vertices, indices, "uv4", 16);
        const uint8_t *uv5 = mesh_extra(mesh, mesh_size, vertices, indices, "uv5", 16);
        const uint8_t *uv6 = mesh_extra(mesh, mesh_size, vertices, indices, "uv6", 16);
        const uint8_t *color = mesh_extra(mesh, mesh_size, vertices, indices, "displayColor", 12);
        const uint8_t *emitter = mesh_extra(mesh, mesh_size, vertices, indices, "emitterUV", 8);
        const uint8_t *atten = mesh_extra(mesh, mesh_size, vertices, indices, "attenuationUV", 8);
        // RealityKit exports the primary UV with V increasing upward.
        // The sampled KTX atlas starts at its top row. Auxiliary primvars
        // carry shader data and must remain in their original coordinates.
        const int rk_uv = strstr(graph->mesh, "/mesh/rk_") != NULL;
        const uint8_t *streams[]={positions,normals,uv,uv1,uv2,uv3,uv4,uv5,uv6,color,emitter,atten};
        graph->center[0] = graph->center[1] = graph->center[2] = 0;
        for (uint32_t v = 0; v < vertices; v++) {
            uint8_t *dst = (uint8_t *)graph->vertex.mapped + (size_t)v * graph->stride;
            for(int k=0;k<12;k++)if(graph->inputs & (1u<<k)){
                size_t width=graph_width[k];
                if(streams[k])memcpy(dst,streams[k]+v*width,width);
                else memset(dst,0,width);
                if(k==2 && rk_uv){
                    float t;
                    memcpy(&t,dst+4,4);
                    t=1.f-t;
                    memcpy(dst+4,&t,4);
                }
                dst+=width;
            }
            for (int axis = 0; axis < 3; axis++) {
                float value;
                memcpy(&value, positions + v * 12 + axis * 4, 4);
                graph->center[axis] += value;
                if(!v || value<graph->low[axis])graph->low[axis]=value;
                if(!v || value>graph->high[axis])graph->high[axis]=value;
                float extent = value < 0 ? -value : value;
                if (extent + 8.0f > rt->far_plane) rt->far_plane = extent + 8.0f;
            }
        }
        if (vertices) {
            graph->center[0] /= (float)vertices;
            graph->center[1] /= (float)vertices;
            graph->center[2] /= (float)vertices;
        }
        memcpy(graph->index.mapped, uv + vertices * 8, (size_t)indices * 2);
        graph->index_count = indices;
        free(mesh);
        memset(graph->args_buf.mapped, 0, graph->args_buf.size);
        // Day/night is fixed for this scene load, including its texture set.
        for (uint16_t u = 0; u < graph->uniform_count && u < 20; u++){
            if(!strcmp(graph->uniform_name[u],"timeOfDay") || !strcmp(graph->uniform_name[u],"timeOfDay_isNight"))
                graph->args[u][0]=rt->night?1.f:0.f;
            memcpy((uint8_t *)graph->args_buf.mapped + u * 16, graph->args[u], 16);
        }
        VkDescriptorSetAllocateInfo set_ai = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = rt->graph_pool, .descriptorSetCount = 1, .pSetLayouts = &rt->graph_set_layout };
        if (vkAllocateDescriptorSets(rt->device, &set_ai, &graph->set) != VK_SUCCESS) continue;
        VkDescriptorBufferInfo frame_info = { graph->frame.buffer, graph->frame.offset, rt->mv?512:96 };
        VkDescriptorBufferInfo args_info = { graph->args_buf.buffer, graph->args_buf.offset, graph->args_buf.size };
        VkWriteDescriptorSet writes[22];
        VkDescriptorImageInfo images[20];
        writes[0] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = graph->set, .dstBinding = 0, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .pBufferInfo = &frame_info };
        writes[1] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = graph->set, .dstBinding = 1, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .pBufferInfo = &args_info };
        uint32_t write_count = 2;
        for (uint32_t binding = 2; binding < 22; binding++) {
            uint32_t slot = binding - 2;
            Texture *texture = slot < graph->tex_count ? find_texture(rt, graph->texture_id[slot]) : NULL;
            uint8_t kind = slot < graph->tex_count ? graph->kind[slot] : 0;
            unsigned address = (kind >> 2) & 15;
            kind &= 3;
            VkImageView fallback = kind == 1 ? rt->dummycube.view : kind == 2 ? rt->dummy3d.view : kind == 3 ? rt->dummyarray.view : rt->dummy2d.view;
            int match = texture && texture->ready && texture->image.kind == kind;
            images[slot] = (VkDescriptorImageInfo){ .sampler = address ? rt->graph_samplers[address] : rt->sampler, .imageView = match ? texture->image.view : fallback, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
            writes[write_count++] = (VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = graph->set, .dstBinding = binding, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &images[slot] };
        }
        vkUpdateDescriptorSets(rt->device, write_count, writes, 0, NULL);
        graph->ready = 1;
        ready++;
    }
    uint32_t programs=0,covered=0;
    for(uint32_t i=0;i<rt->graph_count;i++){
        GraphDraw *g=&rt->graphs[i];
        programs+=g->owns_pipeline;
        if(!g->ready || !g->full_coverage || rt->graph_count>320)continue;
        // Opaque graphs use inclusive depth tests. Keep the LAST surface,
        // even when two material permutations shade the same mesh differently.
        for(uint32_t j=i+1;j<rt->graph_count;j++){
            GraphDraw *b=&rt->graphs[j];
            if(!b->ready || !b->full_coverage || b->inputs!=g->inputs ||
               g->vertex.size!=b->vertex.size || g->index.size!=b->index.size ||
               g->index_count!=b->index_count || memcmp(g->placement,b->placement,64) ||
               memcmp(g->vertex.mapped,b->vertex.mapped,g->vertex.size) ||
               memcmp(g->index.mapped,b->index.mapped,g->index.size))continue;
            g->covered=1;
            drop_buffer(rt,&g->vertex);
            drop_buffer(rt,&g->index);
            drop_buffer(rt,&g->frame);
            drop_buffer(rt,&g->args_buf);
            covered++;
            break;
        }
    }
    LOG("graph programs=%u covered=%u",programs,covered);
    LOG("vulkan graphs %u/%u far %.0f", ready, rt->graph_count, rt->far_plane);
    return 1;
}

void vk_runtime_capture(VkRuntime *rt, JNIEnv *env, jobject obj) {
    Eye *eye = &rt->eyes[0];
    VkDeviceSize bytes = (VkDeviceSize)eye->width * eye->height * 4;
    Buffer readback = {0};
    VkCommandBufferBeginInfo begin = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VkBufferImageCopy region = { .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 },
        .imageExtent = { eye->width, eye->height, 1 } };
    if (!make_buffer(rt, bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
        VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &readback)) goto done;
    if (vkResetCommandBuffer(rt->cmd, 0) || vkBeginCommandBuffer(rt->cmd, &begin)) goto done;
    VkImage source=eye->rendered;
    VkImageLayout layout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    barrier(rt->cmd, source, layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT, VK_IMAGE_ASPECT_COLOR_BIT, 1, 1);
    vkCmdCopyImageToBuffer(rt->cmd, source, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.buffer, 1, &region);
    barrier(rt->cmd,source,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,layout,VK_ACCESS_TRANSFER_READ_BIT,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_IMAGE_ASPECT_COLOR_BIT,1,1);
    VkMemoryBarrier host = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT };
    vkCmdPipelineBarrier(rt->cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &host, 0, NULL, 0, NULL);
    if (vkEndCommandBuffer(rt->cmd) || !submit_wait(rt)) goto done;
    jmethodID save = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, obj), "saveEye", "(Ljava/nio/ByteBuffer;II)V");
    jobject buffer = (*env)->NewDirectByteBuffer(env, readback.mapped, bytes);
    if (save && buffer) (*env)->CallVoidMethod(env, obj, save, buffer, eye->width, eye->height);
done:
    drop_buffer(rt, &readback);
}

float vk_runtime_far(VkRuntime *rt) {
    return rt && rt->far_plane > 4000.0f ? rt->far_plane : 4000.0f;
}

// Reject only when all eight corners lie outside the same side plane.
static int terrain_draw(VkRuntime *rt,Draw *d){
    (void)rt;
    return d->cacheable;
}

static int allocate_terrain(VkRuntime *rt){
    unsigned count=0;
    for(uint32_t i=0;i<rt->draw_count;i++)count+=terrain_draw(rt,&rt->draws[i]);
    if(!count)return 0;
    VkSamplerCreateInfo sampler={.sType=VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    if(vkCreateSampler(rt->device,&sampler,NULL,&rt->terrain_sampler)!=VK_SUCCESS)return 0;
    VkDescriptorSetLayout layouts[4];
    for(int i=0;i<4;i++)layouts[i]=rt->post_set_layout;
    VkDescriptorSetAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool=rt->post_pool,.descriptorSetCount=4,.pSetLayouts=layouts};
    if(vkAllocateDescriptorSets(rt->device,&ai,rt->terrain_sets)!=VK_SUCCESS)return 0;
    for(int e=0;e<2;e++){
        Eye *eye=&rt->eyes[e];
        VkImageView views[3]={0,0,rt->stage_output && eye->full_rate_fb?
                                  eye->full_rate_map.view:eye->rate.view};
        for(int i=0;i<2;i++){
            if(!make_image(rt,eye->width,eye->height,1,1,1,0,
                i?VK_FORMAT_D32_SFLOAT:VK_FORMAT_R16G16B16A16_SFLOAT,
                VK_IMAGE_USAGE_SAMPLED_BIT|(i?VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT:VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT),
                i?VK_IMAGE_ASPECT_DEPTH_BIT:VK_IMAGE_ASPECT_COLOR_BIT,&eye->terrain[i]))return 0;
            views[i]=eye->terrain[i].view;
            VkDescriptorImageInfo image={rt->terrain_sampler,views[i],VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkWriteDescriptorSet write={.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=rt->terrain_sets[e*2+i],
                .descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.descriptorCount=1,.pImageInfo=&image};
            vkUpdateDescriptorSets(rt->device,1,&write,0,NULL);
        }
        VkFramebufferCreateInfo fb={.sType=VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,.renderPass=rt->terrain_pass,
            .attachmentCount=3,.pAttachments=views,.width=eye->width,.height=eye->height,.layers=1};
        if(vkCreateFramebuffer(rt->device,&fb,NULL,&eye->terrain_fb)!=VK_SUCCESS)return 0;
    }
    LOG("static layer ready: %u opaque draws",count);
    return 1;
}

int vk_static_layer(VkRuntime *rt,int enable,int refresh){
    rt->cache_mode=0;
    if(!enable || !rt->terrain_pipeline || rt->cache_failed)return 0;
    if(!rt->terrain_sampler && !allocate_terrain(rt)){
        rt->cache_failed=1;
        for(int e=0;e<2;e++){
            Eye *eye=&rt->eyes[e];
            if(eye->terrain_fb)vkDestroyFramebuffer(rt->device,eye->terrain_fb,NULL);
            eye->terrain_fb=VK_NULL_HANDLE;
            for(int i=0;i<2;i++)drop_image(rt,&eye->terrain[i]);
        }
        return 0;
    }
    if(!rt->eyes[0].terrain_fb || !rt->eyes[1].terrain_fb)return 0;
    rt->cache_mode=refresh?1:2;
    return 1;
}

static int outside_box(const float *low,const float *high,const float *m){
    for(int axis=0;axis<2;axis++)for(int sign=-1;sign<=1;sign+=2){
        float farthest=m[15]+sign*m[12+axis];
        for(int j=0;j<3;j++){
            float k=m[4*j+3]+sign*m[4*j+axis];
            farthest+=k*(k>0?high[j]+2.f:low[j]-2.f);
        }
        if(farthest<0)return 1;
    }
    return 0;
}

static int outside(const Draw *d,const float *m){
    return d->bounded && outside_box(d->low,d->high,m);
}

// Distance is measured from the head center, not an eye or projection.
// Start from source order on every move so exact ties stay deterministic.
static void sort_transparent(VkRuntime *rt,const float *head){
    uint32_t *order=rt->draw_list+rt->list_end;
    float distances[rt->draw_count+1];
    for(uint32_t n=rt->opaque_end;n<rt->list_end;n++){
        uint32_t i=rt->draw_list[n];
        const Draw *d=&rt->draws[i];
        float distance=0;
        for(int axis=0;axis<3;axis++){
            float center=d->bounded?.5f*(d->low[axis]+d->high[axis]):d->center[axis];
            float delta=center-head[axis];
            distance+=delta*delta;
        }
        distances[i]=distance;
        uint32_t j=n;
        while(j>rt->opaque_end && distances[order[j-1]]<distance){
            order[j]=order[j-1];
            j--;
        }
        order[j]=i;
    }
}

int vk_runtime_draw(VkRuntime *rt, int eye, uint32_t image_index, VkExtent2D extent, const float *world_to_proj, const float *eye_pos, const float *head, float time, float time_of_day, float alpha, float gamma,const float *focus) {
    if (!rt->loaded || eye < 0 || eye > 1 || image_index >= rt->eyes[rt->mv?0:eye].image_count) return 0;
    Eye *dst = &rt->eyes[rt->mv?0:eye];
    const unsigned slot=2*rt->bank+eye;
    const VkDeviceSize parameters=rt->bank*rt->parameter_stride;
    memcpy(((uint8_t*)rt->view.mapped+256*slot), world_to_proj, 64);
    memcpy((uint8_t *)((uint8_t*)rt->view.mapped+256*slot) + 128, eye_pos, 12);
    ((uint32_t *)((uint8_t*)rt->view.mapped+256*slot))[40] = 1;
    // Stage shares time across all projections of a frame, but each
    // submission bank has its own uniforms and can change resolution.
    int resized=extent.width!=rt->uniform_extent[rt->bank].width || extent.height!=rt->uniform_extent[rt->bank].height;
    int first=!rt->uniform_extent[rt->bank].width;
    int changed=first || time_of_day!=rt->previous_tod[rt->bank];
    int tick=first || !rt->stage_output || rt->uniform_frame[rt->bank]!=rt->stage_frame;
    if (!eye && (resized || changed || tick)) {
    rt->uniform_frame[rt->bank]=rt->stage_frame;
    if(tick)memcpy((uint8_t *)rt->global.mapped + 256*rt->bank + 16, &time, 4);
    // A frame counter is not a 60 Hz wall clock. Keep the separate global
    // seconds uniform for continuous motion, even on variable refresh displays.
    // Water and rain advance by authored 60 Hz ticks. Drive them from wall
    // time so a 20 FPS content loop cannot stretch or hitch the motion.
    uint32_t frame_count = (uint32_t)(time * 60.0f);
    rt->previous_tod[rt->bank]=time_of_day;
    rt->uniform_extent[rt->bank]=extent;
    for (uint32_t i = 0; i < rt->draw_count; i++) {
        Draw *draw = &rt->draws[i];
        if (!draw->ready) continue;
        uint16_t target = rt->variants[draw->variant].target_offset;
        if (resized && target != 0xFFFF && target + 4 <= draw->uniforms.size) {
            uint16_t size[2] = { extent.width, extent.height };
            memcpy((uint8_t *)draw->uniforms.mapped + parameters + target, size, sizeof(size));
        }
        if (changed && draw->time_offset != 0xFFFF && draw->time_offset + 4 <= draw->uniforms.size) memcpy((uint8_t *)draw->uniforms.mapped + parameters + draw->time_offset, &time_of_day, 4);
        if(!tick)continue;
        if (draw->anim_offset != 0xFFFF && draw->anim_offset + 4 <= draw->uniforms.size) memcpy((uint8_t *)draw->uniforms.mapped + parameters + draw->anim_offset, &time, 4);
        if (draw->frame_offset != 0xFFFF && draw->frame_offset + draw->frame_width <= draw->uniforms.size) {
            if (draw->frame_width == 2) {
                uint16_t narrow = (uint16_t)frame_count;
                memcpy((uint8_t *)draw->uniforms.mapped + parameters + draw->frame_offset, &narrow, 2);
            } else memcpy((uint8_t *)draw->uniforms.mapped + parameters + draw->frame_offset, &frame_count, 4);
        }
    }
    }
    for (uint32_t i = 0; i < rt->graph_count; i++) {
        GraphDraw *graph = &rt->graphs[i];
        if (!graph->ready || graph->covered) continue;
        float *clip = (float *)((uint8_t *)graph->frame.mapped + parameters + 256 * eye);
        for (int col = 0; col < 4; col++) {
            const float *m = graph->placement + 4 * col;
            for (int row = 0; row < 4; row++)
                clip[4 * col + row] = world_to_proj[row] * m[0] + world_to_proj[row+4] * m[1]
                    + world_to_proj[row+8] * m[2] + world_to_proj[row+12] * m[3];
            // Graph-only passes use infinite reversed Z. Mixed passes share the legacy depth buffer.
            if (!rt->draw_count) clip[4 * col + 2] = 0.05f * m[3];
        }
        graph->culled=(!rt->mv || !eye || graph->culled) && graph->fixed_position && outside_box(graph->low,graph->high,clip);
        if(graph->culled && !rt->mv)continue;
        // Graph positions remain local. Invert the orthogonal scaled basis for the eye too.
        const float *p = graph->placement;
        for (int axis = 0; axis < 3; axis++) {
            const float *a = p + 4 * axis;
            float norm2 = a[0]*a[0] + a[1]*a[1] + a[2]*a[2];
            clip[16 + axis] = norm2 > 0 ? ((eye_pos[0]-p[12])*a[0] +
                (eye_pos[1]-p[13])*a[1] + (eye_pos[2]-p[14])*a[2]) / norm2 : 0;
        }
        memcpy((uint8_t *)((uint8_t*)graph->frame.mapped+parameters+256*eye) + 76, &time, 4);
        float tod[4] = { time_of_day, time_of_day >= 0.5f ? 1.0f : 0.0f, 0, 0 };
        memcpy((uint8_t *)((uint8_t*)graph->frame.mapped+parameters+256*eye) + 80, tod, 16);
    }
    // Fill both 256-byte view records before recording the single stereo pass.
    if(rt->mv){
        if(!eye){memcpy(rt->left_focus,focus,sizeof(rt->left_focus));return 1;}
        eye=0;
    }
    if (!eye && vkResetCommandBuffer(rt->cmd, 0) != VK_SUCCESS) return 0;
    VkCommandBufferBeginInfo begin = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT };
    if (!eye && vkBeginCommandBuffer(rt->cmd, &begin) != VK_SUCCESS) return 0;
    if(!eye && rt->stage_queries){
        vkCmdResetQueryPool(rt->cmd,rt->stage_queries,rt->stage_query,3);
        vkCmdWriteTimestamp(rt->cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,rt->stage_queries,rt->stage_query);
    }
    int fixed_rate=rt->full_rate && dst->full_rate_fb && image_index+1==dst->image_count;
    // Preserve the original sub-tile gaze refresh after a full-rate pass.
    if(fixed_rate && dst->tier>=0)dst->tier=10;
    if(rt->rates && !fixed_rate)update_rate(rt,dst,focus);
    VkClearValue clears[4]={0};
    clears[0].color = (VkClearColorValue){ .float32 = { 0.02f, 0.03f, 0.05f, alpha } };
    clears[1].depthStencil = (VkClearDepthStencilValue){ rt->draw_count ? 1.0f : 0.0f, 0 };
    VkRenderPassBeginInfo scene_begin = { .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, .renderPass = rt->scene_pass, .framebuffer = rt->direct?dst->direct[image_index]:dst->scene_fb, .renderArea = { { 0, 0 }, { dst->width, dst->height } }, .clearValueCount = 2, .pClearValues = clears };
    VkOffset2D origin={(dst->width-extent.width)/2,(dst->height-extent.height)/2};
    scene_begin.renderArea=(VkRect2D){origin,extent};
    if(rt->tile_hdr){
        scene_begin.framebuffer=fixed_rate?dst->full_rate_fb:dst->posts[image_index];
        scene_begin.clearValueCount=4;
    }
    VkViewport viewport = { origin.x, origin.y, (float)extent.width, (float)extent.height, 0, 1 };
    VkRect2D scissor = { origin, extent };
    const float *cull_matrix=world_to_proj;
    float clipped_matrix[16];
    if(rt->stage_output && rt->stage_clip.extent.width){
        scissor=rt->stage_clip;
        scene_begin.renderArea=scissor;
        // Cull geometry against the same subregion. Do not modify shader
        // matrices, derivatives or viewport. Include an extra guard pixel
        // on either side in addition to the normal world-space margin.
        memcpy(clipped_matrix,world_to_proj,sizeof(clipped_matrix));
        for(int axis=0;axis<2;axis++){
            float full=axis?extent.height:extent.width;
            float length=axis?scissor.extent.height:scissor.extent.width;
            float start=axis?scissor.offset.y-origin.y:scissor.offset.x-origin.x;
            float center=2.f*start+length-full;
            for(int c=0;c<4;c++)
                clipped_matrix[4*c+axis]=(full*world_to_proj[4*c+axis]-center*world_to_proj[4*c+3])/(length+2.f);
        }
        cull_matrix=clipped_matrix;
    }
    VkDeviceSize zero = 0;
    uint32_t order[rt->draw_count + 1], count = 0;
    int resort=!rt->sorted || memcmp(rt->sort_origin,head,sizeof(rt->sort_origin));
    if(resort){
        if(rt->list_end>rt->opaque_end)sort_transparent(rt,head);
        memcpy(rt->sort_origin,head,sizeof(rt->sort_origin));
        rt->sorted=1;
    }
    for(uint32_t n=0;n<rt->opaque_end;n++){
        uint32_t i=rt->draw_list[n];
        if(!outside(&rt->draws[i],cull_matrix))order[count++]=i;
    }
    uint32_t opaque=count;
    for(uint32_t n=rt->opaque_end;n<rt->list_end;n++){
        uint32_t i=rt->draw_list[rt->list_end+n];
        if(!outside(&rt->draws[i],cull_matrix))order[count++]=i;
    }
    for(int bake=rt->cache_mode==1;bake>=0;bake--){
      VkRenderPassBeginInfo pass=scene_begin;
      if(bake){
          pass.renderPass=rt->terrain_pass;
          pass.framebuffer=dst->terrain_fb;
          pass.clearValueCount=2;
      }
      vkCmdBeginRenderPass(rt->cmd,&pass,VK_SUBPASS_CONTENTS_INLINE);
      vkCmdSetViewport(rt->cmd,0,1,&viewport);
      vkCmdSetScissor(rt->cmd,0,1,&scissor);
      vkCmdBindDescriptorSets(rt->cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,rt->scene_layout,1,1,&rt->scene_set,0,NULL);
      VkPipeline bound=VK_NULL_HANDLE;
      int composed=0,farDepth=0;
      // Stage skips baked draws in the live pass even on a refresh frame.
      if(!bake && (rt->cache_mode==2 || (rt->stage_output && rt->cache_mode==1)) && rt->terrain_pipeline){
          vkCmdBindPipeline(rt->cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,rt->terrain_pipeline);
          vkCmdBindDescriptorSets(rt->cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,rt->terrain_layout,0,2,&rt->terrain_sets[2*eye],0,NULL);
          vkCmdDraw(rt->cmd,3,1,0,0);
          vkCmdBindDescriptorSets(rt->cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,rt->scene_layout,1,1,&rt->scene_set,0,NULL);
          composed=1;
      }
      // Keep LEQUAL and the original color order for equal-depth surfaces.
      int prepass=rt->water_prepass && rt->stage_detail && !rt->cache_mode;
      for(int depthOnly=prepass;depthOnly>=0;depthOnly--)
      for (uint32_t i = 0; i < (depthOnly?opaque:count); i++) {
        Draw *draw = &rt->draws[order[i]];
        Variant *variant = &rt->variants[draw->variant];
        if(rt->cache_mode && terrain_draw(rt,draw)){
            if(!bake) continue;
        }else if(bake)continue;
        int fullTerrain=rt->stage_terrain && variant->bake_pipeline && terrain_draw(rt,draw);
        VkPipeline baked=rt->stage_output && variant->cache_pipeline?variant->cache_pipeline:variant->bake_pipeline;
        VkPipeline pipeline=(bake && rt->tile_hdr)?baked:fullTerrain?variant->bake_pipeline:variant->pipeline;
        if(depthOnly){
            pipeline=variant->depth_pipeline;
            if(!pipeline)continue;
        }
        // A mesh can straddle the frustum while every block misses it.
        // Find the first live run before recording any Vulkan state.
        uint32_t first=0;
        if(draw->blocks){
            while(first<draw->index_count){
                const MeshBlock *b=&draw->blocks[first/BLOCK_INDICES];
                if(!outside_box(b->low,b->high,cull_matrix))break;
                first+=BLOCK_INDICES;
            }
            if(first>=draw->index_count)continue;
        }
        if(rt->stage_output && bound!=pipeline){
            int dome=!(variant->state&1)&&!strncmp(variant->name,"ark_skydome",11);
            if(dome!=farDepth){
                VkViewport vp=viewport;
                if(dome)vp.minDepth=vp.maxDepth=1.f;
                vkCmdSetViewport(rt->cmd,0,1,&vp);
                farDepth=dome;
            }
        }
        if(bound!=pipeline){bound=pipeline;vkCmdBindPipeline(rt->cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,bound);}
        const uint8_t *push=rt->stage_detail && draw->detail_push?draw->detail_push[slot]:draw->push[slot];
        vkCmdPushConstants(rt->cmd, rt->scene_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, rt->push_bytes, push);
        vkCmdBindVertexBuffers(rt->cmd, 0, 1, &draw->vertex.buffer, &zero);
        vkCmdBindIndexBuffer(rt->cmd, draw->index.buffer, 0, VK_INDEX_TYPE_UINT16);
        if(draw->blocks)for(uint32_t j=first+BLOCK_INDICES;j<draw->index_count;j+=BLOCK_INDICES){
            MeshBlock *b=&draw->blocks[j/BLOCK_INDICES];
            if(!outside_box(b->low,b->high,cull_matrix))continue;
            if(first<j)vkCmdDrawIndexed(rt->cmd,j-first,1,first,0,0);
            first=j+BLOCK_INDICES;
        }
        if(first<draw->index_count)vkCmdDrawIndexed(rt->cmd,draw->index_count-first,1,first,0,0);
      }
      if(farDepth)vkCmdSetViewport(rt->cmd,0,1,&viewport);
      if(bake){
          vkCmdEndRenderPass(rt->cmd);
          VkMemoryBarrier ready={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,
              .srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
              .dstAccessMask=VK_ACCESS_SHADER_READ_BIT};
          vkCmdPipelineBarrier(rt->cmd,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|
              VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
              VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,0,1,&ready,0,NULL,0,NULL);
      }
    }
    const Interaction *ui=&rt->interaction;
    int interactive=rt->atlas.image && ui->count;
    if (rt->graph_count || interactive) {
        // Both eyes use the same head center. Keep the original swap order for ties.
        uint32_t *order=rt->graph_order;
        if (resort) {
            uint32_t ordered=0;
            float depth[320];
            for (uint32_t i=0;i<rt->graph_count && ordered<320;i++)
                if (rt->graphs[i].ready && !rt->graphs[i].covered && rt->graphs[i].opaque) order[ordered++]=i;
            uint32_t first=ordered;
            for (uint32_t i=0;i<rt->graph_count && ordered<320;i++) {
                GraphDraw *g=&rt->graphs[i];
                if (!g->ready || g->opaque) continue;
                float distance=0;
                for (int axis = 0; axis < 3; axis++) {
                    float delta=g->center[axis]-head[axis];
                    distance+=delta*delta;
                }
                order[ordered]=i;
                depth[ordered++]=distance;
            }
            for (uint32_t i=first;i<ordered;i++) {
                for (uint32_t j=i+1;j<ordered;j++) if (depth[j]>depth[i]) {
                    float d=depth[i];depth[i]=depth[j];depth[j]=d;
                    uint32_t swap=order[i];order[i]=order[j];order[j]=swap;
                }
            }
            rt->ordered_graphs=ordered;
        }
        VkPipeline active=VK_NULL_HANDLE;
        uint32_t visible=0,binds=0;
        for (uint32_t i = 0; i < rt->ordered_graphs; i++) {
            GraphDraw *graph = &rt->graphs[order[i]];
            if(graph->culled)continue;
            visible++;
            if(active!=graph->pipeline){
                active=graph->pipeline;
                vkCmdBindPipeline(rt->cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,active);
                binds++;
            }
            vkCmdBindDescriptorSets(rt->cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, rt->graph_layout, 0, 1, &graph->set, 1, &(uint32_t){(uint32_t)parameters+256u*eye});
            vkCmdBindVertexBuffers(rt->cmd, 0, 1, &graph->vertex.buffer, &zero);
            vkCmdBindIndexBuffer(rt->cmd, graph->index.buffer, 0, VK_INDEX_TYPE_UINT16);
            vkCmdDrawIndexed(rt->cmd, graph->index_count, 1, 0, 0, 0);
        }
        if(!rt->logged_graphs && rt->graph_count){
            LOG("graph eye=%d visible=%u/%u binds=%u",eye,visible,rt->ordered_graphs,binds);
            if(eye || rt->mv)rt->logged_graphs=1;
        }
        if(interactive){
            vkCmdBindPipeline(rt->cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,rt->interaction_pipeline);
            vkCmdBindDescriptorSets(rt->cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,rt->interaction_layout,0,1,&rt->post_set[2],0,NULL);
            float shape[32]={0};
            if(rt->mv)memcpy(shape,&rt->view.address,sizeof(VkDeviceAddress));
            else memcpy(shape,world_to_proj,64);
            memcpy(shape+16,ui->position,32);
            memcpy(shape+24,ui->right,16);
            memcpy(shape+28,ui->up,16);
            shape[31]=!rt->draw_count;
            vkCmdPushConstants(rt->cmd,rt->interaction_layout,VK_SHADER_STAGE_VERTEX_BIT,0,128,shape);
            vkCmdDraw(rt->cmd,6,ui->count,0,0);
        }
    }
    dst->rendered=dst->images[image_index];
    if(rt->tile_hdr)vkCmdNextSubpass(rt->cmd,VK_SUBPASS_CONTENTS_INLINE);
    else vkCmdEndRenderPass(rt->cmd);
    if(rt->direct){
        return !eye || (vkEndCommandBuffer(rt->cmd)==VK_SUCCESS && submit_wait(rt));
    }
    if(!rt->tile_hdr){
    VkMemoryBarrier sample = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT };
    vkCmdPipelineBarrier(rt->cmd, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 1, &sample, 0, NULL, 0, NULL);
    VkClearValue post_clear;
    post_clear.color = (VkClearColorValue){ .float32 = { 0, 0, 0, 0 } };
    VkRenderPassBeginInfo post_begin = { .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, .renderPass = rt->post_pass, .framebuffer = dst->posts[image_index], .renderArea = { { 0, 0 }, { dst->width, dst->height } }, .clearValueCount = 1, .pClearValues = &post_clear };
    post_begin.renderArea = scissor;
    vkCmdBeginRenderPass(rt->cmd, &post_begin, VK_SUBPASS_CONTENTS_INLINE);
    }
    vkCmdSetViewport(rt->cmd, 0, 1, &viewport);
    vkCmdSetScissor(rt->cmd, 0, 1, &scissor);
    vkCmdBindPipeline(rt->cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, rt->post_pipeline);
    vkCmdBindDescriptorSets(rt->cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, rt->post_layout, 0, 1, &rt->post_set[eye], 0, NULL);
    float pc[3] = { alpha, gamma, time_of_day };
    vkCmdPushConstants(rt->cmd, rt->post_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(pc), pc);
    vkCmdDraw(rt->cmd, 3, 1, 0, 0);
    vkCmdEndRenderPass(rt->cmd);
    return rt->stage_output || (!eye && !rt->mv) || (vkEndCommandBuffer(rt->cmd) == VK_SUCCESS && submit_wait(rt));
}

void vk_runtime_destroy(VkRuntime *rt) {
    if (!rt) return;
    vkDeviceWaitIdle(rt->device);
    for (int eye = 0; eye < 2; eye++) destroy_eye(rt, &rt->eyes[eye]);
    for (uint32_t i = 0; i < rt->draw_count; i++) {
        Draw *draw = &rt->draws[i];
        drop_buffer(rt, &draw->vertex);
        drop_buffer(rt, &draw->index);
        drop_buffer(rt, &draw->uniforms);
        drop_buffer(rt, &draw->instance);
        drop_buffer(rt, &draw->runtime);
        free(draw->uniform);
        free(draw->constants);
        free(draw->blocks);
        free(draw->detail_push);
    }
    for (uint32_t i = 0; i < rt->variant_count; i++) {
        if (rt->variants[i].cache_pipeline) vkDestroyPipeline(rt->device, rt->variants[i].cache_pipeline, NULL);
        if (rt->variants[i].depth_pipeline) vkDestroyPipeline(rt->device, rt->variants[i].depth_pipeline, NULL);
        if (rt->variants[i].bake_pipeline) vkDestroyPipeline(rt->device, rt->variants[i].bake_pipeline, NULL);
        if (rt->variants[i].pipeline) vkDestroyPipeline(rt->device, rt->variants[i].pipeline, NULL);
        if (rt->variants[i].vert) vkDestroyShaderModule(rt->device, rt->variants[i].vert, NULL);
        if (rt->variants[i].frag) vkDestroyShaderModule(rt->device, rt->variants[i].frag, NULL);
    }
    for (uint32_t i = 0; i < rt->texture_count; i++) drop_image(rt, &rt->textures[i].image);
    drop_image(rt,&rt->atlas);
    if(rt->interaction_pipeline)vkDestroyPipeline(rt->device,rt->interaction_pipeline,NULL);
    if(rt->interaction_layout)vkDestroyPipelineLayout(rt->device,rt->interaction_layout,NULL);
    drop_image(rt, &rt->dummy2d);
    drop_image(rt, &rt->dummycube);
    drop_image(rt, &rt->dummy3d);
    drop_image(rt, &rt->dummyarray);
    drop_buffer(rt, &rt->global);
    drop_buffer(rt, &rt->view);
    drop_buffer(rt, &rt->zeros);
    drop_buffer(rt, &rt->staging);
    if(rt->terrain_pipeline)vkDestroyPipeline(rt->device,rt->terrain_pipeline,NULL);
    if(rt->terrain_layout)vkDestroyPipelineLayout(rt->device,rt->terrain_layout,NULL);
    if(rt->terrain_sampler)vkDestroySampler(rt->device,rt->terrain_sampler,NULL);
    if(rt->terrain_pass)vkDestroyRenderPass(rt->device,rt->terrain_pass,NULL);
    if (rt->post_pipeline) vkDestroyPipeline(rt->device, rt->post_pipeline, NULL);
    if (rt->post_vert) vkDestroyShaderModule(rt->device, rt->post_vert, NULL);
    if (rt->post_frag) vkDestroyShaderModule(rt->device, rt->post_frag, NULL);
    for (uint32_t i = 0; i < rt->graph_count; i++) {
        GraphDraw *graph = &rt->graphs[i];
        drop_buffer(rt, &graph->vertex);
        drop_buffer(rt, &graph->index);
        drop_buffer(rt, &graph->frame);
        drop_buffer(rt, &graph->args_buf);
        if (graph->owns_pipeline) vkDestroyPipeline(rt->device, graph->pipeline, NULL);
        if (graph->vert) vkDestroyShaderModule(rt->device, graph->vert, NULL);
        if (graph->frag) vkDestroyShaderModule(rt->device, graph->frag, NULL);
    }
    if (rt->scene_pass) vkDestroyRenderPass(rt->device, rt->scene_pass, NULL);
    if (rt->post_pass) vkDestroyRenderPass(rt->device, rt->post_pass, NULL);
    for (unsigned i=1; i<16; ++i) if (rt->graph_samplers[i]) vkDestroySampler(rt->device,rt->graph_samplers[i],NULL);
    if (rt->sampler) vkDestroySampler(rt->device, rt->sampler, NULL);
    if(rt->water_sampler)vkDestroySampler(rt->device,rt->water_sampler,NULL);
    if (rt->post_sampler) vkDestroySampler(rt->device, rt->post_sampler, NULL);
    if (rt->scene_pool) vkDestroyDescriptorPool(rt->device, rt->scene_pool, NULL);
    if (rt->post_pool) vkDestroyDescriptorPool(rt->device, rt->post_pool, NULL);
    if (rt->graph_pool) vkDestroyDescriptorPool(rt->device, rt->graph_pool, NULL);
    if (rt->graph_layout) vkDestroyPipelineLayout(rt->device, rt->graph_layout, NULL);
    if (rt->graph_set_layout) vkDestroyDescriptorSetLayout(rt->device, rt->graph_set_layout, NULL);
    if (rt->scene_layout) vkDestroyPipelineLayout(rt->device, rt->scene_layout, NULL);
    if (rt->post_layout) vkDestroyPipelineLayout(rt->device, rt->post_layout, NULL);
    if (rt->scene_set_layout) vkDestroyDescriptorSetLayout(rt->device, rt->scene_set_layout, NULL);
    if (rt->empty_layout) vkDestroyDescriptorSetLayout(rt->device, rt->empty_layout, NULL);
    if (rt->input_layout) vkDestroyDescriptorSetLayout(rt->device, rt->input_layout, NULL);
    if (rt->post_set_layout) vkDestroyDescriptorSetLayout(rt->device, rt->post_set_layout, NULL);
    if (rt->fence) vkDestroyFence(rt->device, rt->fence, NULL);
    if (rt->pool) vkDestroyCommandPool(rt->device, rt->pool, NULL);
    free(rt->textures);
    free(rt->variants);
    drop_buffer(rt,&rt->parameters);
    free(rt->draw_list);
    free(rt->draws);
    free(rt->graphs);
    free(rt);
}
