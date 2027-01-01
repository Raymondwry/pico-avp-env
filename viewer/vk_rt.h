#pragma once
#include <jni.h>
#include "vulkan.h"

typedef struct VkRuntime VkRuntime;

int vk_runtime_create(VkRuntime **out, VkPhysicalDevice gpu, VkDevice device, VkQueue queue, uint32_t family, VkFormat swap_format, int rates, int mv);
int vk_runtime_resize(VkRuntime *rt, int eye, uint32_t width, uint32_t height, uint32_t image_count, const VkImage *images);
int vk_runtime_load(VkRuntime *rt, JNIEnv *env, jobject assets, const char *scene, int night);
int vk_runtime_draw(VkRuntime *rt, int eye, uint32_t image_index, VkExtent2D extent, const float *world_to_proj, const float *eye_pos, const float *head, float time, float time_of_day, float alpha, float gamma,const float *focus);
float vk_runtime_far(VkRuntime *rt);
int vk_static_layer(VkRuntime *rt, int enable, int refresh);
void vk_stage_keep_depth(int keep);
typedef struct {
    float position[2][4], right[4], up[4];
    uint32_t count;
} Interaction;
int vk_panel_upload(VkRuntime *rt, JNIEnv *env, jbyteArray rgba);
void vk_interaction(VkRuntime *rt,const Interaction *frame);
void vk_runtime_capture(VkRuntime *rt, JNIEnv *env, jobject obj);
void vk_runtime_destroy(VkRuntime *rt);
