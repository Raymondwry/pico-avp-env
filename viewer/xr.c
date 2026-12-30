#include <jni.h>
#define XR_USE_PLATFORM_ANDROID
#define XR_USE_GRAPHICS_API_VULKAN
#include "vulkan.h"
#include <openxr/openxr_platform.h>
#include "vk_rt.h"
#include <math.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>

extern int usleep(unsigned);
extern int __android_log_print(int, const char *, const char *, ...);

static int streq(const char *a, const char *b) { int i = 0; while (a[i] && a[i] == b[i]) i++; return !a[i] && !b[i]; }
#define CHECK(x) do { XrResult err = (x); if (err < 0) { __android_log_print(6, "Horizon", "line %d result %d", __LINE__, err); goto end; } } while (0)

static void quat_view(float *m, float x, float y, float z, float w, float px, float py, float pz) {
    float xx = x * x, yy = y * y, zz = z * z;
    float xy = x * y, xz = x * z, yz = y * z;
    float wx = w * x, wy = w * y, wz = w * z;
    float r00 = 1 - 2 * (yy + zz), r01 = 2 * (xy - wz), r02 = 2 * (xz + wy);
    float r10 = 2 * (xy + wz), r11 = 1 - 2 * (xx + zz), r12 = 2 * (yz - wx);
    float r20 = 2 * (xz - wy), r21 = 2 * (yz + wx), r22 = 1 - 2 * (xx + yy);
    memset(m, 0, 64);
    m[0] = r00; m[4] = r10; m[8] = r20;
    m[1] = r01; m[5] = r11; m[9] = r21;
    m[2] = r02; m[6] = r12; m[10] = r22;
    m[12] = -(r00 * px + r10 * py + r20 * pz);
    m[13] = -(r01 * px + r11 * py + r21 * pz);
    m[14] = -(r02 * px + r12 * py + r22 * pz);
    m[15] = 1;
}

static void projection(float *m, float left, float right, float down, float up, float far) {
    float l = tanf(left), r = tanf(right), d = tanf(down), u = tanf(up);
    float near = 0.05f;
    if (far < 4000.0f) far = 4000.0f;
    memset(m, 0, 64);
    m[0] = 2.0f / (r - l);
    m[5] = -2.0f / (u - d);
    m[8] = (r + l) / (r - l);
    m[9] = -(u + d) / (u - d);
    m[10] = far / (near - far);
    m[11] = -1.0f;
    m[14] = (far * near) / (near - far);
}

static void mul(float *o, const float *a, const float *b) {
    float r[16];
    for (int c = 0; c < 4; c++) for (int row = 0; row < 4; row++) {
        r[c * 4 + row] = a[row] * b[c * 4] + a[4 + row] * b[c * 4 + 1] + a[8 + row] * b[c * 4 + 2] + a[12 + row] * b[c * 4 + 3];
    }
    memcpy(o, r, 64);
}

static uint32_t split_exts(char *text, const char **out, uint32_t cap) {
    uint32_t count = 0;
    char *cursor = text;
    while (*cursor && count < cap) {
        while (*cursor == ' ') cursor++;
        if (!*cursor) break;
        out[count++] = cursor;
        while (*cursor && *cursor != ' ') cursor++;
        if (*cursor) *cursor++ = 0;
    }
    return count;
}

#include "gaze.h"
typedef struct {
    XrHandTrackerEXT tracker[2];
    PFN_xrLocateHandJointsEXT locate;
    PFN_xrDestroyHandTrackerEXT destroy;
    XrHandJointLocationEXT joints[2][XR_HAND_JOINT_COUNT_EXT];
    int live[2];
    int pinch_ready;
} Wrist;

static void wrist_init(Wrist *w, XrInstance inst, XrSession sess) {
    PFN_xrCreateHandTrackerEXT create = NULL;
    xrGetInstanceProcAddr(inst,"xrCreateHandTrackerEXT",(PFN_xrVoidFunction *)&create);
    xrGetInstanceProcAddr(inst,"xrLocateHandJointsEXT",(PFN_xrVoidFunction *)&w->locate);
    xrGetInstanceProcAddr(inst,"xrDestroyHandTrackerEXT",(PFN_xrVoidFunction *)&w->destroy);
    if (!create || !w->locate || !w->destroy) return;
    for (int i=0;i<2;i++) {
        XrHandTrackerCreateInfoEXT info = {XR_TYPE_HAND_TRACKER_CREATE_INFO_EXT, NULL,
            i ? XR_HAND_RIGHT_EXT : XR_HAND_LEFT_EXT, XR_HAND_JOINT_SET_DEFAULT_EXT};
        XrResult r = create(sess,&info,&w->tracker[i]);
        if (XR_FAILED(r)) {
            __android_log_print(5,"Horizon","hand tracker failed %d",r);
            return;
        }
    }
    __android_log_print(4,"Horizon","wrist trackers ready");
}

static void wrist_frame(Wrist *w, XrSpace space, XrTime time, XrPosef head,float eye_height,const float *gaze,Interaction *ui,JNIEnv *env,jobject obj,jmethodID tap) {
    XrHandJointsLocateInfoEXT info = {XR_TYPE_HAND_JOINTS_LOCATE_INFO_EXT,NULL,space,time};
    XrHandJointLocationEXT (*joints)[XR_HAND_JOINT_COUNT_EXT]=w->joints;
    int *live=w->live;
    int pinch=0;
    for (int i=0;i<2;i++) {
        XrHandJointLocationsEXT out = {XR_TYPE_HAND_JOINT_LOCATIONS_EXT,NULL,0,XR_HAND_JOINT_COUNT_EXT,joints[i]};
        live[i]=XR_SUCCEEDED(w->locate(w->tracker[i],&info,&out)) && out.isActive;
        const XrHandJointLocationEXT *thumb=&joints[i][XR_HAND_JOINT_THUMB_TIP_EXT],*tip=&joints[i][XR_HAND_JOINT_INDEX_TIP_EXT];
        if(!live[i]||!gaze||!(thumb->locationFlags&tip->locationFlags&XR_SPACE_LOCATION_POSITION_VALID_BIT)){
            w->pinch_ready&=~(1<<i);
            continue;
        }
        XrVector3f a=thumb->pose.position,b=tip->pose.position;
        float d2=(a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y)+(a.z-b.z)*(a.z-b.z);
        if(d2>.038f*.038f)w->pinch_ready|=1<<i;
        if(d2<.023f*.023f && (w->pinch_ready&(1<<i))){
            w->pinch_ready&=~(1<<i);
            pinch=1;
        }
    }
    if(!live[0]&&!live[1])return;
    XrQuaternionf r=head.orientation;
    float m[16];
    quat_view(m,r.x,r.y,r.z,r.w,0,0,0);
    const float width=.09f,height=.045f;
    float closest=INFINITY;
    int target=-1;
    float forward=gaze?-(m[2]*gaze[0]+m[6]*gaze[1]+m[10]*gaze[2]):0;
    for(int k=0;k<3;k++){
        ui->right[k]=m[k*4]*width;
        ui->up[k]=m[k*4+1]*height;
    }
    for(int i=0;i<2;i++){
        if(!live[i])continue;
        XrHandJointLocationEXT joint=joints[i][XR_HAND_JOINT_WRIST_EXT];
        if(!(joint.locationFlags&XR_SPACE_LOCATION_POSITION_VALID_BIT))continue;
        XrVector3f p=joint.pose.position;
        if(p.y<head.position.y-.38f)continue;
        p.y+=height;
        float *center=ui->position[ui->count++];
        center[0]=p.x;center[1]=p.y+eye_height;center[2]=p.z;center[3]=(float)i;
        if(forward>.1f){
            float dx=p.x-head.position.x,dy=p.y-head.position.y,dz=p.z-head.position.z;
            float t=-(m[2]*dx+m[6]*dy+m[10]*dz)/forward;
            dx-=gaze[0]*t;dy-=gaze[1]*t;dz-=gaze[2]*t;
            float du=m[0]*dx+m[4]*dy+m[8]*dz,dv=m[1]*dx+m[5]*dy+m[9]*dz;
            float error=du*du+dv*dv;
            if(t>.05f&&fabsf(du)<width*.5f+.012f&&fabsf(dv)<height*.5f+.012f&&error<closest){
                closest=error;target=(int)ui->count-1;
            }
        }
    }
    if(target>=0){
        ui->right[3]=(float)(target+1);
        float *center=ui->position[target];
        float dx=head.position.x-center[0],dy=head.position.y-center[1],dz=head.position.z-center[2];
        float len=sqrtf(dx*dx+dy*dy+dz*dz);
        if(len>1e-4f){center[0]+=dx/len*.018f;center[1]+=dy/len*.018f;center[2]+=dz/len*.018f;}
        if(pinch){
            w->pinch_ready=0;
            (*env)->CallVoidMethod(env,obj,tap,ui->position[target][3]>0?JNI_TRUE:JNI_FALSE);
        }
    }
}
JNIEXPORT jint JNICALL Java_local_pico_horizon_ViewXR_render(JNIEnv *e, jobject obj) {
    Gaze gaze={0}; int tracked=0;
    XrInstance inst = 0;
    XrSession sess = 0;
    int result = -1;
    VkInstance vk_instance = VK_NULL_HANDLE;
    VkDevice vk_device = VK_NULL_HANDLE;
    VkRuntime *runtime = NULL;
    Wrist wrist={0};
    int hands=0, focused=0;
    JavaVM *vm;
    (*e)->GetJavaVM(e, &vm);
    jclass cls = (*e)->GetObjectClass(e, obj);
    jfieldID stop = (*e)->GetFieldID(e, cls, "stop", "Z");
    jfieldID mixed_field = (*e)->GetFieldID(e, cls, "mixed", "Z");
    jfieldID target_field = (*e)->GetFieldID(e, cls, "target", "F");
    jfieldID night_field = (*e)->GetFieldID(e, cls, "night", "Z");
    jfieldID scene_field = (*e)->GetFieldID(e, cls, "scene", "Ljava/lang/String;");
    jstring scene_str = (jstring)(*e)->GetObjectField(e, obj, scene_field);
    const char *scene = (*e)->GetStringUTFChars(e, scene_str, 0);
    int night = (*e)->GetBooleanField(e, obj, night_field);
    jobject assets = (*e)->CallObjectMethod(e, obj, (*e)->GetMethodID(e, cls, "getAssets", "()Landroid/content/res/AssetManager;"));

    PFN_xrInitializeLoaderKHR init;
    CHECK(xrGetInstanceProcAddr(0, "xrInitializeLoaderKHR", (PFN_xrVoidFunction *)&init));
    XrLoaderInitInfoAndroidKHR loader = { XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR, 0, vm, obj };
    CHECK(init((void *)&loader));
    XrInstanceCreateInfoAndroidKHR android = { XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR, 0, vm, obj };
    const char *opt[] = { "XR_FB_passthrough", "XR_FB_composition_layer_settings", "XR_FB_color_space", "XR_EXT_performance_settings" };
    const char *ext[8] = { "XR_KHR_android_create_instance", "XR_KHR_vulkan_enable" };
    uint32_t extCount = 2;
    int hasPass = 0, hasLayerSettings = 0, hasColorSpace = 0, hasPerf = 0;
    XrExtensionProperties props[512] = {0};
    uint32_t ne = 0;
    for (int i = 0; i < 512; i++) props[i].type = XR_TYPE_EXTENSION_PROPERTIES;
    if (xrEnumerateInstanceExtensionProperties(0, 512, &ne, props) == 0) {
        for (unsigned i = 0; i < ne; i++) {
            char *a = props[i].extensionName;
            if(!hands&&streq(a,XR_EXT_HAND_TRACKING_EXTENSION_NAME)){hands=1;ext[extCount++]=a;}
            if(!tracked&&streq(a,XR_EXT_EYE_GAZE_INTERACTION_EXTENSION_NAME)){tracked=1;ext[extCount++]=a;}
            if (streq(a, opt[0]) && !hasPass) {
                jclass build = (*e)->FindClass(e, "android/os/Build");
                jstring model = (*e)->GetStaticObjectField(e, build, (*e)->GetStaticFieldID(e, build, "DEVICE", "Ljava/lang/String;"));
                const char *device = (*e)->GetStringUTFChars(e, model, 0);
                if (!streq(device, "swan")) { hasPass = 1; ext[extCount++] = opt[0]; }
                (*e)->ReleaseStringUTFChars(e, model, device);
            }
            if (streq(a, opt[1]) && !hasLayerSettings) { hasLayerSettings = 1; ext[extCount++] = opt[1]; }
            if (streq(a, opt[2]) && !hasColorSpace) { hasColorSpace = 1; ext[extCount++] = opt[2]; }
            if (streq(a, opt[3]) && !hasPerf) { hasPerf = 1; ext[extCount++] = opt[3]; }
        }
    }
    XrInstanceCreateInfo ci = { XR_TYPE_INSTANCE_CREATE_INFO, &android, 0, { "Horizon", 1, "Horizon", 1, XR_MAKE_VERSION(1, 0, 0) }, 0, 0, extCount, ext };
    if (xrCreateInstance(&ci, &inst) < 0) {
        hands=tracked=hasLayerSettings = hasColorSpace = hasPerf = 0;
        ci.enabledExtensionCount = hasPass ? 3 : 2;
        if (hasPass) ext[2] = opt[0];
        if (xrCreateInstance(&ci, &inst) < 0) { hasPass = 0; ci.enabledExtensionCount = 2; CHECK(xrCreateInstance(&ci, &inst)); }
    }
    __android_log_print(4, "Horizon", "vulkan session pass=%d ss=%d color=%d perf=%d", hasPass, hasLayerSettings, hasColorSpace, hasPerf);
    XrSystemGetInfo gi = { XR_TYPE_SYSTEM_GET_INFO, 0, XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY };
    XrSystemId sys;
    CHECK(xrGetSystem(inst, &gi, &sys));

    PFN_xrGetVulkanGraphicsRequirementsKHR req = 0;
    PFN_xrGetVulkanInstanceExtensionsKHR inst_ext = 0;
    PFN_xrGetVulkanDeviceExtensionsKHR dev_ext = 0;
    PFN_xrGetVulkanGraphicsDeviceKHR get_gpu = 0;
    CHECK(xrGetInstanceProcAddr(inst, "xrGetVulkanGraphicsRequirementsKHR", (PFN_xrVoidFunction *)&req));
    CHECK(xrGetInstanceProcAddr(inst, "xrGetVulkanInstanceExtensionsKHR", (PFN_xrVoidFunction *)&inst_ext));
    CHECK(xrGetInstanceProcAddr(inst, "xrGetVulkanDeviceExtensionsKHR", (PFN_xrVoidFunction *)&dev_ext));
    CHECK(xrGetInstanceProcAddr(inst, "xrGetVulkanGraphicsDeviceKHR", (PFN_xrVoidFunction *)&get_gpu));
    XrGraphicsRequirementsVulkanKHR gr = { XR_TYPE_GRAPHICS_REQUIREMENTS_VULKAN_KHR };
    CHECK(req(inst, sys, &gr));
    uint32_t inst_len = 0, dev_len = 0;
    CHECK(inst_ext(inst, sys, 0, &inst_len, 0));
    CHECK(dev_ext(inst, sys, 0, &dev_len, 0));
    char *inst_text = calloc(inst_len + 1, 1);
    char *dev_text = calloc(dev_len + 1, 1);
    CHECK(inst_ext(inst, sys, inst_len, &inst_len, inst_text));
    CHECK(dev_ext(inst, sys, dev_len, &dev_len, dev_text));
    const char *inst_names[32];
    const char *dev_names[32];
    uint32_t inst_count = split_exts(inst_text, inst_names, 32);
    uint32_t dev_count = split_exts(dev_text, dev_names, 32);
    VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_2 };
    VkInstanceCreateInfo ici = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app, .enabledExtensionCount = inst_count, .ppEnabledExtensionNames = inst_names };
    if (vkCreateInstance(&ici, NULL, &vk_instance) != VK_SUCCESS) { __android_log_print(6, "Horizon", "vkCreateInstance"); goto end; }
    VkPhysicalDevice gpu = VK_NULL_HANDLE;
    CHECK(get_gpu(inst, sys, vk_instance, &gpu));

    VkPhysicalDeviceDescriptorIndexingFeatures indexing = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_INDEXING_FEATURES };
    VkPhysicalDeviceBufferDeviceAddressFeatures address = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES, .pNext = &indexing };
    VkPhysicalDeviceFeatures2 features = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &address };
    vkGetPhysicalDeviceFeatures2(gpu, &features);
    VkPhysicalDeviceMultiviewFeatures multiview = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTIVIEW_FEATURES };
    VkPhysicalDeviceShaderFloat16Int8Features float16 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT16_INT8_FEATURES };
    VkPhysicalDeviceFeatures2 query = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &multiview };
    multiview.pNext = &float16;
    vkGetPhysicalDeviceFeatures2(gpu, &query);
    if (!multiview.multiview || !features.features.shaderInt64 || !address.bufferDeviceAddress) { __android_log_print(6, "Horizon", "missing vulkan features"); goto end; }
    features.features.shaderInt64 = VK_TRUE;
    float16.shaderFloat16 = VK_TRUE;
    address.bufferDeviceAddress = VK_TRUE;
    indexing.runtimeDescriptorArray = VK_TRUE;
    indexing.shaderSampledImageArrayNonUniformIndexing = VK_TRUE;
    indexing.descriptorBindingPartiallyBound = VK_TRUE;
    indexing.descriptorBindingSampledImageUpdateAfterBind = VK_TRUE;
    indexing.descriptorBindingUpdateUnusedWhilePending = VK_TRUE;
    VkPhysicalDeviceFragmentShadingRateFeaturesKHR rate={VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR};
    query.pNext=&rate;
    vkGetPhysicalDeviceFeatures2(gpu,&query);
    VkPhysicalDeviceFragmentShadingRatePropertiesKHR rateProps={VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_PROPERTIES_KHR};
    VkPhysicalDeviceProperties2 info2={VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,&rateProps};
    vkGetPhysicalDeviceProperties2(gpu,&info2);
    int rates=rate.attachmentFragmentShadingRate && dev_count<32 &&
        rateProps.maxFragmentShadingRateAttachmentTexelSize.width>=16 && rateProps.maxFragmentShadingRateAttachmentTexelSize.height>=16 &&
        rateProps.minFragmentShadingRateAttachmentTexelSize.width<=16 && rateProps.minFragmentShadingRateAttachmentTexelSize.height<=16;
    if(rates)dev_names[dev_count++]=VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME;
    rate.pipelineFragmentShadingRate=rate.primitiveFragmentShadingRate=0;
    float16.pNext = rates?&rate:NULL;
    __android_log_print(4,"Horizon","stereo batch rates=%d aniso=%d",rates,features.features.samplerAnisotropy);
    multiview.multiview = VK_TRUE;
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
    free(families);
    float priority = 1.0f;
    VkDeviceQueueCreateInfo qinfo = { .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = family, .queueCount = 1, .pQueuePriorities = &priority };
    VkDeviceCreateInfo dinfo = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext = &features, .queueCreateInfoCount = 1, .pQueueCreateInfos = &qinfo, .enabledExtensionCount = dev_count, .ppEnabledExtensionNames = dev_names };
    if (vkCreateDevice(gpu, &dinfo, NULL, &vk_device) != VK_SUCCESS) { __android_log_print(6, "Horizon", "vkCreateDevice"); goto end; }
    VkQueue queue;
    vkGetDeviceQueue(vk_device, family, 0, &queue);

    XrGraphicsBindingVulkanKHR binding = { XR_TYPE_GRAPHICS_BINDING_VULKAN_KHR, 0, vk_instance, gpu, vk_device, family, 0 };
    XrSessionCreateInfo sc = { XR_TYPE_SESSION_CREATE_INFO, &binding, 0, sys };
    CHECK(xrCreateSession(inst, &sc, &sess));
    if (hasColorSpace) {
        PFN_xrSetColorSpaceFB setCS = 0;
        xrGetInstanceProcAddr(inst, "xrSetColorSpaceFB", (PFN_xrVoidFunction *)&setCS);
        if (setCS) {
            XrResult cr = setCS(sess, XR_COLOR_SPACE_P3_FB);
            if (cr < 0) cr = setCS(sess, XR_COLOR_SPACE_REC709_FB);
            __android_log_print(4, "Horizon", "colorSpace res=%d", cr);
        }
    }
    if (hasPerf) {
        PFN_xrPerfSettingsSetPerformanceLevelEXT setPerf = 0;
        xrGetInstanceProcAddr(inst, "xrPerfSettingsSetPerformanceLevelEXT", (PFN_xrVoidFunction *)&setPerf);
        if (setPerf) {
            XrResult r1 = setPerf(sess, XR_PERF_SETTINGS_DOMAIN_CPU_EXT, XR_PERF_SETTINGS_LEVEL_SUSTAINED_HIGH_EXT);
            XrResult r2 = setPerf(sess, XR_PERF_SETTINGS_DOMAIN_GPU_EXT, XR_PERF_SETTINGS_LEVEL_SUSTAINED_HIGH_EXT);
            __android_log_print(4, "Horizon", "perf cpu=%d gpu=%d", r1, r2);
        }
    }
    XrSpace space;
    XrReferenceSpaceCreateInfo rc = { XR_TYPE_REFERENCE_SPACE_CREATE_INFO, 0, XR_REFERENCE_SPACE_TYPE_LOCAL, { { 0, 0, 0, 1 } } };
    CHECK(xrCreateReferenceSpace(sess, &rc, &space));
    if(hands) wrist_init(&wrist,inst,sess);
    XrSwapchain swap[2];
    XrSwapchainImageVulkanKHR imgs[2][8] = {0};
    uint32_t count;
    int64_t formats[256];
    int64_t fmt = 0;
    CHECK(xrEnumerateSwapchainFormats(sess, 0, &count, 0));
    __android_log_print(4, "Horizon", "swapchain formats %u", count);
    if (count > 256) goto end;
    CHECK(xrEnumerateSwapchainFormats(sess, count, &count, formats));
    for(uint32_t i=0;i<count;i++)if(formats[i]==43||formats[i]==50)__android_log_print(4,"Horizon","supports sRGB %lld",(long long)formats[i]);
    int64_t prefer[] = { VK_FORMAT_B8G8R8A8_SRGB, VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_SRGB };
    for (int p = 0; p < 4 && !fmt; p++) for (uint32_t i = 0; i < count; i++) if (formats[i] == prefer[p]) fmt = prefer[p];
    if (!fmt && count) fmt = formats[0];
    __android_log_print(4, "Horizon", "chosen vk fmt %lld", (long long)fmt);
    float gamma = (fmt == VK_FORMAT_B8G8R8A8_SRGB || fmt == VK_FORMAT_R8G8B8A8_SRGB) ? 0.0f : 1.0f;
    XrViewConfigurationView sizes[2] = { { XR_TYPE_VIEW_CONFIGURATION_VIEW }, { XR_TYPE_VIEW_CONFIGURATION_VIEW } };
    CHECK(xrEnumerateViewConfigurationViews(inst, sys, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 2, &count, sizes));
    if (count != 2) goto end;
    int width[2], height[2];
    for (int eye = 0; eye < 2; eye++) {
        __android_log_print(4,"Horizon","eye %d max %ux%u",eye,sizes[eye].maxImageRectWidth,sizes[eye].maxImageRectHeight);
        width[eye] = sizes[eye].maxImageRectWidth>=3840?3840:sizes[eye].maxImageRectWidth;
        height[eye] = sizes[eye].maxImageRectHeight>=3552?3552:sizes[eye].maxImageRectHeight;
        __android_log_print(4, "Horizon", "eye %d %dx%d", eye, width[eye], height[eye]);
    }
    int mv=0;
    if(rates && width[0]==width[1] && height[0]==height[1] &&
       (streq(scene,"Jellyfish") || streq(scene,"Ibis"))){
        VkPhysicalDeviceFragmentShadingRatePropertiesKHR props={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_PROPERTIES_KHR};
        VkPhysicalDeviceProperties2 gpu_props={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,.pNext=&props};
        vkGetPhysicalDeviceProperties2(gpu,&gpu_props);
        mv=props.layeredShadingRateAttachments;
        __android_log_print(4,"Horizon","layered VRS=%d viewMask=%d",mv,mv?3:1);
    }
    if (!vk_runtime_create(&runtime, gpu, vk_device, queue, family, (VkFormat)fmt,rates,mv)) { __android_log_print(6, "Horizon", "vulkan runtime"); goto end; }
    XrCompositionLayerPassthroughFB pass = { XR_TYPE_COMPOSITION_LAYER_PASSTHROUGH_FB };
    int capture=(*e)->GetBooleanField(e,obj,(*e)->GetFieldID(e,cls,"capture","Z"));
    int alpha = 0;
    if (hasPass) {
        PFN_xrCreatePassthroughFB create = 0;
        PFN_xrCreatePassthroughLayerFB make = 0;
        xrGetInstanceProcAddr(inst, "xrCreatePassthroughFB", (PFN_xrVoidFunction *)&create);
        xrGetInstanceProcAddr(inst, "xrCreatePassthroughLayerFB", (PFN_xrVoidFunction *)&make);
        XrPassthroughCreateInfoFB pci = { XR_TYPE_PASSTHROUGH_CREATE_INFO_FB, 0, XR_PASSTHROUGH_IS_RUNNING_AT_CREATION_BIT_FB };
        XrPassthroughLayerCreateInfoFB lci = { XR_TYPE_PASSTHROUGH_LAYER_CREATE_INFO_FB, 0, 0, XR_PASSTHROUGH_IS_RUNNING_AT_CREATION_BIT_FB, XR_PASSTHROUGH_LAYER_PURPOSE_RECONSTRUCTION_FB };
        if (create && make && create(sess, &pci, &lci.passthrough) == 0) make(sess, &lci, &pass.layerHandle);
    }
    XrEnvironmentBlendMode modes[16];
    if (!pass.layerHandle && xrEnumerateEnvironmentBlendModes(inst, sys, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 16, &count, modes) == 0)
        for (int i = 0; i < count; i++) if (modes[i] == XR_ENVIRONMENT_BLEND_MODE_ALPHA_BLEND) alpha = 1;
    (*e)->SetBooleanField(e, obj, mixed_field, pass.layerHandle || alpha);
    for (int i = 0; i < 2; i++) {
        XrSwapchainCreateInfo si = { XR_TYPE_SWAPCHAIN_CREATE_INFO, 0, 0, XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | ((capture)?XR_SWAPCHAIN_USAGE_TRANSFER_SRC_BIT:0), fmt, 1, width[i], height[i], 1, 1, 1 };
        if(mv)si.arraySize=2;
        CHECK(xrCreateSwapchain(sess, &si, &swap[i]));
        for (int j = 0; j < 8; j++) imgs[i][j].type = XR_TYPE_SWAPCHAIN_IMAGE_VULKAN_KHR;
        CHECK(xrEnumerateSwapchainImages(swap[i], 0, &count, 0));
        if (count > 8) goto end;
        CHECK(xrEnumerateSwapchainImages(swap[i], count, &count, (XrSwapchainImageBaseHeader *)imgs[i]));
        VkImage images[8];
        for (uint32_t j = 0; j < count; j++) images[j] = imgs[i][j].image;
        if (!vk_runtime_resize(runtime, i, width[i], height[i], count, images)) { __android_log_print(6, "Horizon", "swapchain views"); goto end; }
        if(mv){swap[1]=swap[0];break;}
    }
    if ((*e)->GetBooleanField(e, obj, stop)) { result = 0; goto end; }
    if (!vk_runtime_load(runtime, e, assets, scene, night)) { __android_log_print(6, "Horizon", "scene load %s", scene); goto end; }
    jfieldID pixels=(*e)->GetFieldID(e,cls,"wristImage","[B");
    jmethodID tap=(*e)->GetMethodID(e,cls,"openWristWindow","(Z)V");
    jbyteArray atlas=NULL;
    __android_log_print(4, "Horizon", "vulkan swapchain ready pass=%d alpha=%d", pass.layerHandle != 0, alpha);
    int running = 0, submitted = 0;
    tracked=tracked&&gaze_setup(&gaze,inst,sys,sess);
    __android_log_print(4,"Horizon","eye gaze binding=%d",tracked);
    const float eye_height = streq(scene, "Starfish") ? 0.0f : 1.55f;
    float immersion = 1;
    XrCompositionLayerProjectionView cached[2]={0};
    XrTime rendered_at=0;
    int background=0,reused=0;
    float cached_immersion=0;
    XrView anchor[2]={0};
    XrTime anchor_time=0;
    int stable=0,hits=0,bakes=0,disable_cache=0;
    float baseline=0;
    long started = 0;
    float scale = 1.f;
    double workload = 0;
    int samples=0; float pressure=0;
    XrTime last_gaze=0;
    float last_dir[3]={0};
    XrCompositionLayerSettingsFB layerSettings = { XR_TYPE_COMPOSITION_LAYER_SETTINGS_FB, 0, XR_COMPOSITION_LAYER_SETTINGS_QUALITY_SUPER_SAMPLING_BIT_FB | XR_COMPOSITION_LAYER_SETTINGS_NORMAL_SHARPENING_BIT_FB };
    while (!(*e)->GetBooleanField(e, obj, stop)) {
        XrEventDataBuffer event = { XR_TYPE_EVENT_DATA_BUFFER };
        while (xrPollEvent(inst, &event) == XR_SUCCESS) {
            if (event.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
                XrSessionState state = ((XrEventDataSessionStateChanged *)&event)->state;
                focused=state==XR_SESSION_STATE_FOCUSED;
                background=state==XR_SESSION_STATE_VISIBLE;
                anchor_time=0;
                stable=0;
                baseline=0;
                hits=bakes=samples=reused=0;
                workload=0;
                rendered_at=0;
                if(!focused) wrist.pinch_ready=0;
                __android_log_print(4, "Horizon", "state %d", state);
                (*e)->SetBooleanField(e, obj, (*e)->GetFieldID(e, cls, "focusedXR", "Z"), state == XR_SESSION_STATE_FOCUSED);
                if (state == XR_SESSION_STATE_READY) { XrSessionBeginInfo bi = { XR_TYPE_SESSION_BEGIN_INFO, 0, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO }; CHECK(xrBeginSession(sess, &bi)); running = 1; }
                if (state >= XR_SESSION_STATE_STOPPING) { if (state == XR_SESSION_STATE_STOPPING) xrEndSession(sess); result = 0; goto end; }
            }
            event.type = XR_TYPE_EVENT_DATA_BUFFER;
            event.next = 0;
        }
        if (!running) { usleep(10000); continue; }
        XrFrameState frame = { XR_TYPE_FRAME_STATE };
        CHECK(xrWaitFrame(sess, 0, &frame));
        CHECK(xrBeginFrame(sess, 0));
        XrCompositionLayerProjectionView pv[2] = {0};
        int fresh=0;
        XrCompositionLayerProjection layer = { XR_TYPE_COMPOSITION_LAYER_PROJECTION, hasLayerSettings ? &layerSettings : 0, 0, space, 2, pv };
        int mixed = (*e)->GetBooleanField(e, obj, mixed_field);
        if (pass.layerHandle || alpha) layer.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT | XR_COMPOSITION_LAYER_UNPREMULTIPLIED_ALPHA_BIT;
        const XrCompositionLayerBaseHeader *layers[2] = { (void *)&pass, (void *)&layer };
        XrFrameEndInfo fe = { XR_TYPE_FRAME_END_INFO, 0, frame.predictedDisplayTime, alpha ? XR_ENVIRONMENT_BLEND_MODE_ALPHA_BLEND : XR_ENVIRONMENT_BLEND_MODE_OPAQUE, 0, layers + (!pass.layerHandle) };
        if (!frame.shouldRender)rendered_at=anchor_time=0;
        if (frame.shouldRender) {
            XrViewLocateInfo li = { XR_TYPE_VIEW_LOCATE_INFO, 0, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, frame.predictedDisplayTime, space };
            XrViewState vs = { XR_TYPE_VIEW_STATE };
            XrView v[2] = { { XR_TYPE_VIEW }, { XR_TYPE_VIEW } };
            CHECK(xrLocateViews(sess, &li, &vs, 2, &count, v));
            if (count == 2 && (vs.viewStateFlags & XR_VIEW_STATE_ORIENTATION_VALID_BIT)) {
                float goal = mixed ? (*e)->GetFloatField(e, obj, target_field) : 1.0f;
                immersion += 0.21f * (goal - immersion);
                if (fabsf(goal - immersion) < 0.001f) immersion = goal;
                if (!started) started = frame.predictedDisplayTime;
                float time = (float)(frame.predictedDisplayTime - started) * 1e-9f;
                float time_of_day = night ? 1.0f : 0.0f;
                const XrVector3f left = v[0].pose.position, right = v[1].pose.position;
                float head[3] = { (left.x + right.x) * .5f, (left.y + right.y) * .5f + eye_height,
                                        (left.z + right.z) * .5f };
                Interaction ui={0};
                float dir[3];
                int valid=focused&&tracked&&gaze_frame(&gaze,sess,space,frame.predictedDisplayTime,dir);
                if(valid){
                    last_gaze=frame.predictedDisplayTime;
                    memcpy(last_dir,dir,sizeof(last_dir));
                }
                // Bridge short blinks only for shading, never for button activation.
                if(!focused)last_gaze=0;
                int held=!valid && last_gaze && frame.predictedDisplayTime-last_gaze<100000000;
                if(focused && wrist.tracker[0] && wrist.tracker[1]){
                    if(!atlas){
                        atlas=(*e)->GetObjectField(e,obj,pixels);
                        if(!vk_panel_upload(runtime,e,atlas)){
                            (*e)->DeleteLocalRef(e,atlas);
                            atlas=NULL;
                        }
                    }
                    XrPosef center=v[0].pose;
                    center.position=(XrVector3f){head[0],head[1]-eye_height,head[2]};
                    if(atlas)wrist_frame(&wrist,space,frame.predictedDisplayTime,center,eye_height,valid?dir:NULL,&ui,e,obj,tap);
                }
                vk_interaction(runtime,&ui);
                if(valid!=gaze.valid){gaze.valid=valid;__android_log_print(4,"Horizon","eye gaze active=%d",valid);}
                // Resubmit the last released images with their ORIGINAL poses for reprojection.
                XrTime age=frame.predictedDisplayTime-rendered_at;
                int reuse=background && rendered_at && age>0 && age<40000000 &&
                    immersion==goal && immersion==cached_immersion && !ui.count &&
                    (vs.viewStateFlags&XR_VIEW_STATE_POSITION_VALID_BIT);
                for(int i=0;reuse && i<2;i++){
                    XrVector3f a=v[i].pose.position,b=cached[i].pose.position;
                    float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;
                    XrQuaternionf q=v[i].pose.orientation,r=cached[i].pose.orientation;
                    // At most 2 mm translation and ~0.5 degrees rotation.
                    reuse=x*x+y*y+z*z<.000004f &&
                        fabsf(q.x*r.x+q.y*r.y+q.z*r.z+q.w*r.w)>.9999905f &&
                        !memcmp(&v[i].fov,&cached[i].fov,sizeof(XrFovf));
                }
                if(reuse){
                    if(stable<12)stable++;
                    memcpy(pv,cached,sizeof(pv));
                    fe.layerCount=pass.layerHandle?2:1;
                    rendered_at=0; // Never skip two consecutive environment draws.
                    reused++;
                    goto submit_layers;
                }
                // Keep both layers in one pose. OpenXR receives the actual render
                // pose, not the newer tracking pose, so it can correct rotation.
                int eligible=background && !ui.count && immersion==goal &&
                    (vs.viewStateFlags&XR_VIEW_STATE_POSITION_VALID_BIT) && !disable_cache;
                int match=eligible && anchor_time && frame.predictedDisplayTime>anchor_time &&
                    frame.predictedDisplayTime-anchor_time<200000000;
                for(int i=0;match && i<2;i++){
                    XrVector3f a=v[i].pose.position,b=anchor[i].pose.position;
                    XrQuaternionf q=v[i].pose.orientation,r=anchor[i].pose.orientation;
                    float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;
                    match=x*x+y*y+z*z<.000004f &&
                        fabsf(q.x*r.x+q.y*r.y+q.z*r.z+q.w*r.w)>.9999905f &&
                        !memcmp(&v[i].fov,&anchor[i].fov,sizeof(XrFovf));
                }
                if(!eligible || rendered_at || (anchor_time && !match && frame.predictedDisplayTime-anchor_time<200000000))
                    stable=0;
                if(vk_static_layer(runtime,eligible && baseline>0 && stable>=6,!match)){
                    if(match){
                        memcpy(v,anchor,sizeof(anchor));
                        XrVector3f a=v[0].pose.position,b=v[1].pose.position;
                        head[0]=(a.x+b.x)*.5f;
                        head[1]=(a.y+b.y)*.5f+eye_height;
                        head[2]=(a.z+b.z)*.5f;
                        hits++;
                    }else{
                        memcpy(anchor,v,sizeof(anchor));
                        anchor_time=frame.predictedDisplayTime;
                        bakes++;
                    }
                }else anchor_time=0;
                rendered_at=0;
                struct timespec before, after;
                clock_gettime(CLOCK_MONOTONIC, &before);
                uint32_t index;
                for (int i = 0; i < 2; i++) {
                    if(!mv || !i){
                    CHECK(xrAcquireSwapchainImage(swap[i], 0, &index));
                    XrSwapchainImageWaitInfo wi = { XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO, 0, XR_INFINITE_DURATION };
                    CHECK(xrWaitSwapchainImage(swap[i], &wi));
                    }
                    float view_m[16], proj[16], world_to_proj[16];
                    XrQuaternionf q = v[i].pose.orientation;
                    XrVector3f p = v[i].pose.position;
                    float eye[3] = { p.x, p.y + eye_height, p.z };
                    quat_view(view_m, q.x, q.y, q.z, q.w, eye[0], eye[1], eye[2]);
                    projection(proj, v[i].fov.angleLeft, v[i].fov.angleRight, v[i].fov.angleDown, v[i].fov.angleUp, vk_runtime_far(runtime));
                    mul(world_to_proj, proj, view_m);
                    float uv[3]={.5f,.5f,pressure};
                    if(!valid)uv[2]=held?-1.f:-1.f-pressure;
                    if(valid || held)gaze_uv(world_to_proj,valid?dir:last_dir,uv);
                    VkExtent2D extent = { width[i] * scale, height[i] * scale };
                    int drawn = vk_runtime_draw(runtime, i, index, extent, world_to_proj, eye, head, time, time_of_day, immersion, gamma,uv);

                    if (!drawn) {
                        __android_log_print(6, "Horizon", "draw failed %s eye=%d", scene, i);
                        xrEndFrame(sess, &fe);
                        goto end;
                    }
                    pv[i] = (XrCompositionLayerProjectionView){ XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW, 0, v[i].pose, v[i].fov, { swap[i], { { (width[i]-extent.width)/2, (height[i]-extent.height)/2 }, { extent.width, extent.height } }, mv?i:0 } };
                }
                if (!submitted && capture) vk_runtime_capture(runtime,e,obj);
                for(int i=0;i<(mv?1:2);i++) CHECK(xrReleaseSwapchainImage(swap[i], 0));
                clock_gettime(CLOCK_MONOTONIC, &after);
                // One command buffer and one fence for both eyes. Exclude startup and xrWaitFrame.
                if (submitted && frame.predictedDisplayPeriod > 0) {
                    double ns = (after.tv_sec - before.tv_sec) * 1e9 + after.tv_nsec - before.tv_nsec;
                    workload += ns / frame.predictedDisplayPeriod;
                    if (++samples == 24) {
                        float load = workload / samples;
                        if(background && !hits && !bakes && reused>=12)baseline=load;
                        if(background && baseline>0 && hits+bakes>=12 && load>baseline*1.05f)disable_cache=1;
                        __android_log_print(4, "Horizon", "stereo load %.2f scale %.2f reused=%d/24 draws static=%d refresh=%d off=%d", load, scale,reused,hits,bakes,disable_cache);
                        hits=bakes=0;
                        reused=0;
                        // Preserve native resolution. Adapt the peripheral shading budget only.
                        if(load>1.04f)pressure=fminf(1.f,pressure+.25f);
                        else if(load<.80f)pressure=fmaxf(0.f,pressure-.10f);
                        samples = 0;
                        workload = 0;
                    }
                }
                fe.layerCount = pass.layerHandle ? 2 : 1;
                fresh=background && !ui.count && immersion==goal &&
                    (vs.viewStateFlags&XR_VIEW_STATE_POSITION_VALID_BIT);
            }
        }
submit_layers:;
        XrResult er = xrEndFrame(sess, &fe);
        if (er == XR_ERROR_LAYER_INVALID && hasLayerSettings) { hasLayerSettings = 0; continue; }
        CHECK(er);
        if(fresh && er==XR_SUCCESS){
            memcpy(cached,pv,sizeof(cached));
            cached_immersion=immersion;
            rendered_at=frame.predictedDisplayTime;
        }else rendered_at=0;
        if (!submitted && fe.layerCount && er == XR_SUCCESS) {
            submitted = 1;
            __android_log_print(4, "Horizon", "first stereo frame submitted alpha=%d immersion=%.2f", alpha, immersion);

        }
    }
    result = 0;
end:
    for(int i=0;i<2;i++) if(wrist.tracker[i]) wrist.destroy(wrist.tracker[i]);
    if (runtime) vk_runtime_destroy(runtime);
    if(gaze.space)xrDestroySpace(gaze.space);
    if (sess) xrDestroySession(sess);
    if(gaze.set)xrDestroyActionSet(gaze.set);
    if (vk_device) vkDestroyDevice(vk_device, NULL);
    if (vk_instance) vkDestroyInstance(vk_instance, NULL);
    if (inst) xrDestroyInstance(inst);
    if (scene) (*e)->ReleaseStringUTFChars(e, scene_str, scene);
    return result;
}
