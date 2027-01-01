// Stage backend: share the native scene, HDR, water and material graph passes.
#define HORIZON_STAGE_BACKEND 1
#include "../vk_rt.c"
#include "resolve.h"
#include "stereo_base.h"
extern void *ANativeWindow_fromSurface(JNIEnv*,jobject);
extern void ANativeWindow_release(void*);
typedef struct {VkStructureType type;const void *next;VkFlags flags;void *window;} AndroidSurface;
extern VkResult vkCreateAndroidSurfaceKHR(VkInstance,const AndroidSurface*,const VkAllocationCallbacks*,VkSurfaceKHR*);
#define REQ(x) do{if(!(x)){result=__LINE__;LOG("stage failure line %d",result);goto cleanup;}}while(0)
#define VK(x) REQ((x)==VK_SUCCESS)

// Columns of the inverse camera rotation for each Vulkan cube layer.
static const int axes[6][3]={{3,2,1},{-3,2,-1},{1,3,2},{1,-3,-2},{1,2,-3},{-1,2,3}};
static float component(const float *v,int axis){
 return axis>0?v[axis-1]:-v[-axis-1];
}
static float face_depth(int face,const float *head){
 float z=component(head+6,axes[face][2]);
 for(int j=0;j<3;j++)z-=head[6+j]*head[9+j]/head[12];
 return z;
}
// Maximum forward distance, in cube radii, occurs at a corner. Leave a
// margin behind the head plane for stereo separation and motion.
static int behind_head(int face,const float *head){
 return face_depth(face,head)+fabsf(component(head+6,axes[face][0]))+
        fabsf(component(head+6,axes[face][1]))<-.20f;
}
// The atlas is world locked. Only discard a cell if every point in it
// is outside the guarded cone. Retain the rear margin during head motion.
// Bound the affine dot product at its maximal corner in each UV cell.
static unsigned visible_cells(int face,const float *head,int side,int offset,float limit,VkRect2D *clip){
 const int *axis=axes[face];
 float dx=component(head+6,axis[0]),dy=-component(head+6,axis[1]);
 float z=face_depth(face,head);
 const int knots[]={0,1,2,3,4};
 unsigned mask=0;
 int x0=4,x1=0,y0=4,y1=0;
 for(int j=0;j<4;j++)for(int i=0;i<4;i++){
  float x=.5f*knots[i+(dx>0)]-1.f,y=.5f*knots[j+(dy>0)]-1.f;
  if(z+dx*x+dy*y<limit)continue;
  mask|=1u<<(j*4+i);
  if(knots[i]<x0)x0=knots[i];
  if(knots[i+1]>x1)x1=knots[i+1];
  if(knots[j]<y0)y0=knots[j];
  if(knots[j+1]>y1)y1=knots[j+1];
 }
 if(!mask)return 65535;
 // Retain the original viewport, projection and derivatives. Expand the
 // rendered area past the blit taps and align it to full shading-rate tiles.
 int l=x0?(offset+side*x0/4-4)&~15:offset;
 int t=y0?(offset+side*y0/4-4)&~15:offset;
 int r=x1<4?(offset+side*x1/4+19)&~15:offset+side;
 int b=y1<4?(offset+side*y1/4+19)&~15:offset+side;
 *clip=(VkRect2D){{l,t},{r-l,b-t}};
 return mask;
}

static void face_matrix(float m[16],int face,const float p[3],float far,const float *offset,float radius,float coverage){
 float k=far/(far-.05f);
 memset(m,0,64);
 for(int a=0;a<3;a++){
  int v=axes[face][a],c=abs(v)-1;
  float sign=v>0?1:-1;
  m[4*c+a]=sign*(a==1?-1:a==2?k:1);
  m[12+a]=-p[c]*m[4*c+a];
  if(a==2){m[4*c+3]=sign;m[15]=-sign*p[c];m[14]-=.05f*k;}
 }
 // Project through the actual Stage face from each eye, not the cube center.
 float distance=radius-component(offset,axes[face][2]);
 for(int r=0;r<2;r++){
  float shift=component(offset,axes[face][r])*(r?-1:1);
  for(int c=0;c<4;c++)m[4*c+r]=(distance*m[4*c+r]+shift*m[4*c+3])*coverage/radius;
 }
}

// Intersect the world-space gaze ray with the physical cube, including the
// Stage center offset. A gaze near a seam requests a crop on both faces.
typedef struct { int left,top,width; } Detail;
static Detail detail_box(int face,int tile,int visible,const float *head,const float *dir){
 float w=component(dir,axes[face][2]);
 if(w<.40f)return (Detail){0};
 float distance=(head[12]-component(head+9,axes[face][2]))/w;
 int width=tile>=3000?tile/3:tile>=1800?960:736;
 int origin[2];
 for(int r=0;r<2;r++){
  int axis=axes[face][r];
  float hit=component(head+9,axis)+distance*component(dir,axis);
  float pixel=.5f*tile+(r?-.5f:.5f)*visible*hit/head[12];
  if(pixel<-.28f*width||pixel>tile+.28f*width)return (Detail){0};
  int start=(int)floorf((pixel-.5f*width+8)/16)*16;
  origin[r]=start<0?0:start>tile-width?tile-width:start;
 }
 return (Detail){origin[0],origin[1],width};
}

// Narrow the original projection, not the eye separation or the scene.
static void crop_matrix(float *m,Detail box,int tile){
 float scale=(float)tile/box.width;
 for(int r=0;r<2;r++){
  float center=(2.f*(r?box.top:box.left)+box.width-tile)/tile;
  for(int c=0;c<4;c++)m[4*c+r]=(m[4*c+r]-center*m[4*c+3])*scale;
 }
}

static int face_span(int face,int n){
 return face==4?n:(face==2||face==3)?n/3:n/2;
}

// Resolve the ceiling once at the original density. Copy the four quarters
// for both eyes, with a three-pixel overlap at each internal edge. No filtering.
static void scatter_ceiling(VkCommandBuffer cmd,VkImage src,VkImage dst,int n){
 VkImageCopy regions[8];
 int q=n/6;
 for(int e=0;e<2;e++)for(int j=0;j<2;j++)for(int i=0;i<2;i++){
  regions[4*e+2*j+i]=(VkImageCopy){
   .srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
   .srcOffset={i?q-3:3,e*2*q+(j?q-3:3),0},
   .dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
   .dstOffset={n+n/2+(i?j:2)*q,e*n+n/2+(i?2:j)*q,0},
   .extent={q,q,1}};
 }
 barrier(cmd,src,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
  VK_ACCESS_TRANSFER_WRITE_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT,VK_IMAGE_ASPECT_COLOR_BIT,1,1);
 vkCmdCopyImage(cmd,src,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,dst,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,8,regions);
 barrier(cmd,src,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
  VK_ACCESS_TRANSFER_READ_BIT,VK_ACCESS_TRANSFER_WRITE_BIT,VK_IMAGE_ASPECT_COLOR_BIT,1,1);
}

static int dump_layer(JNIEnv *env,jobject obj,jmethodID save,VkRuntime *rt,VkImage image,
                      VkImageLayout layout,VkImageAspectFlags aspect,uint32_t w,uint32_t h,int depth,const char *name){
 if(!save||!image)return 0;
 VkDeviceSize bytes=(VkDeviceSize)w*h*4;
 Buffer readback={0};
 VkCommandBufferBeginInfo begin={VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
 VkBufferImageCopy region={.imageSubresource={aspect,0,0,1},.imageExtent={w,h,1}};
 if(!make_buffer(rt,bytes,VK_BUFFER_USAGE_TRANSFER_DST_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,&readback))return 0;
 if(vkResetCommandBuffer(rt->cmd,0)||vkBeginCommandBuffer(rt->cmd,&begin)){drop_buffer(rt,&readback);return 0;}
 barrier(rt->cmd,image,layout,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
         depth?VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT:VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_TRANSFER_READ_BIT,
         VK_ACCESS_TRANSFER_READ_BIT,aspect,1,1);
 vkCmdCopyImageToBuffer(rt->cmd,image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,readback.buffer,1,&region);
 barrier(rt->cmd,image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,layout,VK_ACCESS_TRANSFER_READ_BIT,
         depth?VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT:VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,aspect,1,1);
 VkMemoryBarrier host={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT};
 vkCmdPipelineBarrier(rt->cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&host,0,NULL,0,NULL);
 int ok=!vkEndCommandBuffer(rt->cmd)&&submit_wait(rt);
 if(ok){
  jobject buffer=(*env)->NewDirectByteBuffer(env,readback.mapped,bytes);
  jstring label=(*env)->NewStringUTF(env,name);
  if(buffer&&label)(*env)->CallVoidMethod(env,obj,save,buffer,w,h,depth,label);
  if(buffer)(*env)->DeleteLocalRef(env,buffer);
  if(label)(*env)->DeleteLocalRef(env,label);
 }
 drop_buffer(rt,&readback);
 return ok;
}

JNIEXPORT jint JNICALL Java_local_pico_horizon_HorizonStage_render(
 JNIEnv *env,jobject obj,jobject surface,jobject assets,jint n,jint guard,jfloat ipd,jstring name,jboolean night,jstring root){
 int result=-1;
 if(!name||(*env)->GetStringUTFLength(env,name)>=32)return -1;
 char scene[32]={0};
 (*env)->GetStringUTFRegion(env,name,0,(*env)->GetStringLength(env,name),scene);
 Java_local_pico_horizon_ViewXR_setPackRoot(env,obj,root);
 void *window=ANativeWindow_fromSurface(env,surface);
 if(!window)return -1;
 VkInstance inst=0;VkDevice d=0;VkSurfaceKHR surf=0;VkSwapchainKHR swap=0;
 VkRuntime *rt=0;Image eye[2]={0},gaze[2]={0},layered={0},ceiling={0};Resolve resolve={0};
 StereoBase history={0};
 int stereo=0;
 VkFence acquired=0;
 VkExtent2D size={2*n,2*n};
 const char *ext[]={"VK_KHR_surface","VK_KHR_android_surface","VK_KHR_swapchain",VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME};
 VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.apiVersion=VK_API_VERSION_1_2};
 VkInstanceCreateInfo ci={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app,.enabledExtensionCount=2,.ppEnabledExtensionNames=ext};
 VK(vkCreateInstance(&ci,0,&inst));
 AndroidSurface ac={VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR,0,0,window};
 VK(vkCreateAndroidSurfaceKHR(inst,&ac,0,&surf));
 uint32_t count=1;VkPhysicalDevice gpu;VK(vkEnumeratePhysicalDevices(inst,&count,&gpu));
 VkPhysicalDeviceFragmentShadingRateFeaturesKHR rate={VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR};
 VkPhysicalDeviceVulkan12Features v12={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,.pNext=&rate};
 VkPhysicalDeviceMultiviewFeatures mv={VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTIVIEW_FEATURES,&v12};
 VkPhysicalDeviceFeatures2 features={VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,&mv};
 vkGetPhysicalDeviceFeatures2(gpu,&features);
 VkPhysicalDeviceFragmentShadingRatePropertiesKHR rp={VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_PROPERTIES_KHR};
 VkPhysicalDeviceProperties2 properties={VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,&rp};
 vkGetPhysicalDeviceProperties2(gpu,&properties);
 int rates=rate.attachmentFragmentShadingRate &&
  rp.minFragmentShadingRateAttachmentTexelSize.width<=16&&rp.minFragmentShadingRateAttachmentTexelSize.height<=16&&
  rp.maxFragmentShadingRateAttachmentTexelSize.width>=16&&rp.maxFragmentShadingRateAttachmentTexelSize.height>=16;
 rate.pipelineFragmentShadingRate=rate.primitiveFragmentShadingRate=0;
 if(!rates)v12.pNext=NULL;
 stereo=rates&&mv.multiview&&rp.layeredShadingRateAttachments&&
        (!strcmp(scene,"Jellyfish")||!strcmp(scene,"Ibis"));
 LOG("Stage scene=%s night=%d VRS=%d multiview=%d",scene,night,rates,stereo);
 REQ(v12.bufferDeviceAddress&&v12.shaderFloat16&&mv.multiview&&features.features.shaderInt64);
 VkQueueFamilyProperties q[32];count=32;vkGetPhysicalDeviceQueueFamilyProperties(gpu,&count,q);
 uint32_t family=0;
 for(;family<count;family++){
  VkBool32 ok;VK(vkGetPhysicalDeviceSurfaceSupportKHR(gpu,family,surf,&ok));
  if(ok&&(q[family].queueFlags&VK_QUEUE_GRAPHICS_BIT)&&(q[family].queueFlags&VK_QUEUE_COMPUTE_BIT))break;
 }
 REQ(family<count);
 float priority=1;
 VkDeviceQueueCreateInfo qi={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,.queueFamilyIndex=family,.queueCount=1,.pQueuePriorities=&priority};
 VkDeviceCreateInfo di={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.pNext=&features,.queueCreateInfoCount=1,.pQueueCreateInfos=&qi,.enabledExtensionCount=1+rates,.ppEnabledExtensionNames=ext+2};
 VK(vkCreateDevice(gpu,&di,0,&d));
 VkQueue queue;vkGetDeviceQueue(d,family,0,&queue);
 VkSurfaceCapabilitiesKHR caps;VK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu,surf,&caps));
 REQ(size.width<=caps.maxImageExtent.width&&size.height<=caps.maxImageExtent.height&&(caps.supportedUsageFlags&VK_IMAGE_USAGE_TRANSFER_DST_BIT));
 VkFormat fmt=VK_FORMAT_R8G8B8A8_UNORM;
 VkFormatProperties props;vkGetPhysicalDeviceFormatProperties(gpu,fmt,&props);
 VkFormatFeatureFlags blit=VK_FORMAT_FEATURE_BLIT_SRC_BIT|VK_FORMAT_FEATURE_BLIT_DST_BIT|VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
 REQ((props.optimalTilingFeatures&blit)==blit);
 VkSwapchainCreateInfoKHR sc={.sType=VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,.surface=surf,
  .minImageCount=caps.minImageCount,.imageFormat=fmt,.imageColorSpace=VK_COLOR_SPACE_SRGB_NONLINEAR_KHR,
  .imageExtent=size,.imageArrayLayers=1,.imageUsage=VK_IMAGE_USAGE_TRANSFER_DST_BIT,
  .preTransform=caps.currentTransform,.compositeAlpha=caps.supportedCompositeAlpha&-caps.supportedCompositeAlpha,
  .presentMode=VK_PRESENT_MODE_FIFO_KHR,.clipped=VK_TRUE};
 int aa=(caps.supportedUsageFlags&VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)&&
        size.width<=properties.properties.limits.maxFramebufferWidth&&size.height<=properties.properties.limits.maxFramebufferHeight;
 const int high=aa?2*(n/3):n;
 if(aa)sc.imageUsage|=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
 VK(vkCreateSwapchainKHR(d,&sc,0,&swap));
 VkImage images[16];count=16;VK(vkGetSwapchainImagesKHR(d,swap,&count,images));
 VkFenceCreateInfo fc={VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};VK(vkCreateFence(d,&fc,0,&acquired));
 jclass early=(*env)->GetObjectClass(env,obj);
 jmethodID diagnose=(*env)->GetMethodID(env,early,"diagnose","()Z");
 jmethodID saveLayer=(*env)->GetMethodID(env,early,"saveLayer","(Ljava/nio/ByteBuffer;IIILjava/lang/String;)V");
 int diagnosing=diagnose&&(*env)->CallBooleanMethod(env,obj,diagnose);
 // The base is already in the atlas/history before any independent HD
 // draw. Only layer inspection needs both intermediate images to persist.
 int separate=diagnosing && aa && !stereo;
 Image *detailEyes=separate?gaze:eye;
 vk_stage_keep_depth(diagnosing);
 REQ(vk_runtime_create(&rt,gpu,d,queue,family,fmt,rates,stereo));
 rt->stage_output=1;
 // A 2x1 intermediate rate keeps vertical detail along the horizon.
 if(rates){
  PFN_vkGetPhysicalDeviceFragmentShadingRatesKHR queryRates=
   (PFN_vkGetPhysicalDeviceFragmentShadingRatesKHR)vkGetInstanceProcAddr(inst,"vkGetPhysicalDeviceFragmentShadingRatesKHR");
  VkPhysicalDeviceFragmentShadingRateKHR modes[32]={0};
  uint32_t num=32;
  for(unsigned i=0;i<num;i++)modes[i].sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_KHR;
  if(queryRates&&queryRates(gpu,&num,modes)==VK_SUCCESS)
   for(unsigned i=0;i<num;i++)
    if((modes[i].sampleCounts&VK_SAMPLE_COUNT_1_BIT)&&modes[i].fragmentSize.width==2&&modes[i].fragmentSize.height==1)
     rt->stage_half_rate=1;
  LOG("Stage VRS transition=%d",rt->stage_half_rate);
 }
 float af=features.features.samplerAnisotropy?properties.properties.limits.maxSamplerAnisotropy:1.f;
 if(af>2){
  VkSamplerCreateInfo si={.sType=VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,.magFilter=VK_FILTER_LINEAR,.minFilter=VK_FILTER_LINEAR,
   .mipmapMode=VK_SAMPLER_MIPMAP_MODE_LINEAR,.anisotropyEnable=VK_TRUE,.maxAnisotropy=af,.maxLod=16.f};
  VkSampler sampler;
  VK(vkCreateSampler(d,&si,0,&sampler));
  vkDestroySampler(d,rt->sampler,0);
  rt->sampler=sampler;
 }
 const VkImageUsageFlags usage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;
 if(stereo){
  REQ(make_image(rt,high,high,1,1,2,3,fmt,usage,VK_IMAGE_ASPECT_COLOR_BIT,&layered));
  REQ(vk_runtime_resize(rt,0,high,high,1,&layered.image));
  // The Stage resolve uses separate 2D views of the two Multiview layers.
  for(int e=0;e<2;e++){
   eye[e].image=layered.image;
   VkImageViewCreateInfo vi={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.image=layered.image,
    .viewType=VK_IMAGE_VIEW_TYPE_2D,.format=fmt,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,e,1}};
   VK(vkCreateImageView(d,&vi,0,&eye[e].view));
  }
 }else for(int e=0;e<2;e++){
  REQ(make_image(rt,high,high,1,1,1,0,fmt,usage,VK_IMAGE_ASPECT_COLOR_BIT,&eye[e]));
  VkImage outputs[2]={eye[e].image,VK_NULL_HANDLE};
  uint32_t outputCount=1;
  if(separate){
   REQ(make_image(rt,high,high,1,1,1,0,fmt,usage,VK_IMAGE_ASPECT_COLOR_BIT,&gaze[e]));
   outputs[1]=gaze[e].image;
   outputCount=2;
  }
  REQ(vk_runtime_resize(rt,e,high,high,outputCount,outputs));
 }
 REQ(vk_runtime_load(rt,env,assets,scene,night));
 REQ(make_image(rt,n/3,2*(n/3),1,1,1,0,fmt,VK_IMAGE_USAGE_TRANSFER_SRC_BIT|
     VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,VK_IMAGE_ASPECT_COLOR_BIT,&ceiling));
 if(aa)aa=create_resolve(&resolve,rt,AAssetManager_fromJava(env,assets),detailEyes,size,images,count,&ceiling);
 LOG("Stage gaze SSAA=%d AF=%.0f atlas=%ux%u images=%u",aa,af,size.width,size.height,count);
 jclass clazz=(*env)->GetObjectClass(env,obj);
 jmethodID pose=(*env)->GetMethodID(env,clazz,"pose","()[F"),first=(*env)->GetMethodID(env,clazz,"firstFrame","()V");
 jmethodID active=(*env)->GetMethodID(env,clazz,"awaitActive","()Z");
 jmethodID sampleGaze=(*env)->GetMethodID(env,clazz,"sampleGaze","()[F");
 jmethodID thermalLevel=(*env)->GetMethodID(env,clazz,"thermalLevel","()I");
 REQ(pose&&first&&active&&sampleGaze&&thermalLevel);
 if(aa && !make_image(rt,BASE_LIMIT,BASE_LIMIT,1,1,HISTORY_LAYERS,3,fmt,usage|VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                      VK_IMAGE_ASPECT_COLOR_BIT,&history.storage))drop_image(rt,&history.storage);
 LOG("independent stereo base=%d",history.storage.image!=VK_NULL_HANDLE);
 VkCommandBuffer cmd=rt->cmd;VkCommandBufferBeginInfo begin={VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
 VK(vkBeginCommandBuffer(cmd,&begin));
 if(history.storage.image)barrier(cmd,history.storage.image,VK_IMAGE_LAYOUT_UNDEFINED,
     VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,0,VK_ACCESS_TRANSFER_READ_BIT,VK_IMAGE_ASPECT_COLOR_BIT,1,HISTORY_LAYERS);
 barrier(cmd,ceiling.image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
  0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_IMAGE_ASPECT_COLOR_BIT,1,1);
 for(int e=0;e<2-stereo;e++){
  barrier(cmd,eye[e].image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,0,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_IMAGE_ASPECT_COLOR_BIT,1,1+stereo);
  if(gaze[e].image)barrier(cmd,gaze[e].image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,0,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_IMAGE_ASPECT_COLOR_BIT,1,1);
 }
 VK(vkEndCommandBuffer(cmd));REQ(submit_wait(rt));
 VkCommandBuffer commands[2]={cmd};
 VkCommandBufferAllocateInfo alloc={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
  .commandPool=rt->pool,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};
 VK(vkAllocateCommandBuffers(d,&alloc,commands+1));
 int primary=4,cached=-1,hits=0,skipped=0,stable=0,crops=0,moved=0;
 Detail previous={0};
 float previousLook[3]={0};
 float lastGaze[3]={0},lastValid=-1;
 int lateUpdates=0,thermal=0,staticHeld=0,staticHits=0,dumped=0;
 float nextThermal=0,stillSince=0,restRay[3]={0};
 float anchor[16]={0};
 float far=fmaxf(4000,vk_runtime_far(rt));
 // Content belongs to a particular acquired image, not the last presented one.
 float updated[16][6]={{0}},complete[16][6]={{0}};
 int initialized[16]={0};
 struct timespec start,now;clock_gettime(CLOCK_MONOTONIC,&start);
 for(int frame=0;;frame++){
  if(!(*env)->CallBooleanMethod(env,obj,active))break;
  // Sample after any swapchain back-pressure, not before waiting for a buffer.
  uint32_t idx;VK(vkAcquireNextImageKHR(d,swap,1000000000,0,acquired,&idx));
  VK(vkWaitForFences(d,1,&acquired,VK_TRUE,1000000000));VK(vkResetFences(d,1,&acquired));
  jfloatArray data=(*env)->CallObjectMethod(env,obj,pose);
  if(!data)break;
  float head[16];(*env)->GetFloatArrayRegion(env,data,0,16,head);(*env)->DeleteLocalRef(env,data);
  clock_gettime(CLOCK_MONOTONIC,&now);
  float time=(now.tv_sec-start.tv_sec)+(now.tv_nsec-start.tv_nsec)*1e-9f;
  if(time>=nextThermal){
   thermal=(*env)->CallIntMethod(env,obj,thermalLevel);
   nextThermal=time+2.f;
  }
  int tracked=head[13]!=0||head[14]!=0||head[15]!=0;
  if(tracked){memcpy(lastGaze,head+13,sizeof(lastGaze));lastValid=time;}
  int held=!tracked&&time-lastValid<.1f;
  if(held)memcpy(head+13,lastGaze,sizeof(lastGaze));
  const float *dir=head+(tracked||held?13:6);
  float lookDot=0;
  for(int a=0;a<3;a++)lookDot+=previousLook[a]*head[6+a];
  memcpy(previousLook,head+6,sizeof(previousLook));
  // At most 6 degrees inside the head plane, including polar faces.
  // Restore the original rear margin for fast turns or interrupted tracking.
  float limitDot=lookDot>.999f?.09f:-.16f;
  int best=primary;
  for(int i=0;i<6;i++)if(component(dir,axes[i][2])>component(dir,axes[best][2]))best=i;
  if(component(dir,axes[best][2])>component(dir,axes[primary][2])+.06f)primary=best;
  float delta=0,turn=0;
  for(int a=0;a<3;a++){
   float v=head[a]-anchor[a],p=head[a+9]-anchor[a+9];
   delta+=v*v+p*p;
   float r=head[a+3]-anchor[a+3];
   turn+=r*r;
  }
  // The textured cube stays world-aligned. Only eye motion affects its
  // projection, not saccades. Use one pose for cached and animated layers.
  if(cached!=primary||delta>.000008f||turn>.000075f){
   memcpy(anchor,head,sizeof(anchor));stable=0;cached=primary;history.valid=0;
  }else stable++;
  // One pose for both eyes and every layer. An eye translation, change of
  // dominant face, or stereo baseline rotation invalidates the entire epoch.
  int cache=history.storage.image && stable>=2 && lookDot>.999f;
  if(!cache)history.valid=0;
  const float *view=cache?anchor:head;
  int reused=0,queued=0;
  rt->stage_frame=(uint32_t)frame;
  int firstDraw=1,mask=0,pending=0;
  for(int f=0;f<6;f++){
   // A cube face extends at most 54.74 degrees from its normal.
   // Reuse only rear faces with a safety margin. Recheck orientation every frame.
   float facing=component(head+6,axes[f][2]);
   float ttl=facing<-.55f?1.f:facing<-.43f?.25f:0.f;
   // Do not refresh an entirely hidden face on a timer. Keep its actual
   // timestamp: turning back must immediately refresh an expired image.
   int hidden=cache && facing<-.55f && behind_head(f,head);
   if(initialized[idx]&&f!=primary&&ttl>0&&(hidden||time-updated[idx][f]<ttl))skipped++;
   else mask|=1<<f;
  }
  // Finish all base faces before compositing any crops. One late gaze
  // sample is shared by both eyes and by every face along a cube seam.
  int detailMask=0,sampled=0,drawn=mask;
  Detail boxes[6]={0};
  for(int detail=0;detail<2;detail++){
   if(detail){
    if(diagnosing&&!dumped&&!stereo&&frame>=8){
     if(pending){VK(vkWaitForFences(d,1,&rt->fence,VK_TRUE,UINT64_MAX));VK(vkResetFences(d,1,&rt->fence));pending=0;}
     for(int e=0;e<2;e++){
      char color[32],depth[32];
      snprintf(color,sizeof(color),"raw-e%d",e);
      snprintf(depth,sizeof(depth),"depth-base-e%d",e);
      dump_layer(env,obj,saveLayer,rt,eye[e].image,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,VK_IMAGE_ASPECT_COLOR_BIT,high,high,0,color);
      dump_layer(env,obj,saveLayer,rt,rt->eyes[e].depth.image,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,VK_IMAGE_ASPECT_DEPTH_BIT,high,high,1,depth);
     }
    }
    mask=detailMask;
   }
   while(mask){
   // The primary is always a live draw. Batch all retained stereo pairs
   // into its command buffer instead of submitting and fencing each blit.
   unsigned others=mask&~(1u<<primary);
   int face=__builtin_ctz(!detail && others?others:(unsigned)mask);
   float dot=component(head+6,axes[face][2]);
   mask&=~(1<<face);
   cmd=rt->cmd=commands[rt->bank];
   updated[idx][face]=time;

   int tile=face_span(face,n);
   // Overscan into real neighboring rays, rather than stretching edge pixels.
   // This span matches the UV endpoints used by the Stage mesh.
   int visible=tile-2*guard-1;
   VkImage target=face==2?ceiling.image:images[idx];
   int stride=face==2?tile:n;
   int x=face==4||face==2?0:face<2?n:n+n/2;
   int top=face==1||face==3?n/2:0;
   Detail box=boxes[face];
   // The base projection stays fixed while gaze moves within the face.
   int limit=high;
   int base=face==primary||dot>.65f||(!frame&&face==4)?(tile>limit?limit:tile):
            dot>.30f?(tile>1536?1536:tile):dot>-.35f?896:512;
   int side=detail?2*box.width:base;
   int offset=(high-side)/2;
   // Keep the 1.0.10 live terrain path. Reusing a baked colour/depth pair
   // made the primary face switch shading whenever tracking jitter reset stable.
   vk_static_layer(rt,0,0);
   staticHeld=0;
   rt->stage_terrain=!detail && face==primary && stable>=6 && !stereo;
   // Each detail output pixel receives four independently shaded samples.
   // The old stationary terrain bake used full-rate shading. Preserve that
   // coverage without replaying cached depth into a different render pass.
   rt->full_rate=detail || (rt->stage_terrain && rt->cache_failed);
   // Match the higher-density neighbour along the common edge.
   rt->edge_band=0;
   if(!detail && side<face_span(primary,n) && face!=primary){
    for(int k=0;k<2;k++){
     int axis=axes[face][k]*(k?-1:1);
     if(abs(axis)==abs(axes[primary][2])){
      int edge=2*k+(axis==axes[primary][2]);
      rt->edge_band=(side<<2)|edge;
     }
    }
   }
   rt->stage_clip=(VkRect2D){0};
   unsigned cells=65535;
   // Never reuse any surface that can touch the high resolution layer.
   // Near a seam all contributing projections update in the same epoch.
   int retain=!detail && cache && face!=primary && side<=BASE_LIMIT &&
              component(dir,axes[face][2])<.36f && dot<.55f;
   // Key the exact sampling pattern too. A face with off-axis projected
   // gaze uses full rate so moving gaze cannot inherit coarser samples.
   if(retain && component(dir,axes[face][2])>.10f)rt->full_rate=1;
   int key=side*2+rt->full_rate;
   int replay=retain && (history.valid&(1<<face)) && history.key[face]==key &&
              frame-history.frame[face]<3 && (frame+face)%3!=0 &&
              time-history.stamp[face]<.18f;
   if(!detail){
    if(!retain && initialized[idx] && face!=2 && face!=primary && time-complete[idx][face]<.8f)
     cells=visible_cells(face,head,side,offset,limitDot,&rt->stage_clip);
    if(cells==65535)complete[idx][face]=time;
   }
   if(detail){
    crops++;
    if(face==primary){
     if(previous.width&&(previous.left!=box.left||previous.top!=box.top))moved++;
     previous=box;
    }
   }
   if(replay){
    queued|=1<<face;
    reused|=1<<face;
    hits++;
    continue;
   }
   for(int e=0;e<2;e++){
    float p[3],m[16],physical[3];
    for(int a=0;a<3;a++){
     float delta=(e-.5f)*ipd*view[3+a];
     p[a]=view[a]+delta;
     physical[a]=view[9+a]+delta;
    }
    face_matrix(m,face,p,far,physical,head[12],(float)visible/tile);
    // Keep a rendered guard texel around upscaled views for bilinear taps.
    if(detail)crop_matrix(m,box,tile);
    else if(side<tile)for(int c=0;c<4;c++)for(int r=0;r<2;r++)m[4*c+r]*=(side-4.f)/side;
    // An off-axis face must not get a second full-rate spot at its center.
    // Project the actual gaze even beyond the face, retaining the soft edge
    // of the high-rate region at seams. The detail pass is always full rate.
    float focus[]={-1.f,-1.f,tracked?0.f:-1.f};
    float w=component(dir,axes[face][2]);
    if(!detail&&w>.1f)for(int r=0;r<2;r++){
     float projected=(m[r]*dir[0]+m[4+r]*dir[1]+m[8+r]*dir[2])/w;
     focus[r]=.5f+.5f*(float)side/high*fminf(3.f,fmaxf(-3.f,projected));
    }
    REQ(vk_runtime_draw(rt,e,detail&&separate,(VkExtent2D){side,side},m,p,view,time,night?1.f:0.f,1,1,focus));
   }
   // The runtime leaves the stereo command buffer open in Stage mode.
   if(firstDraw){
    barrier(cmd,images[idx],initialized[idx]?VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_IMAGE_ASPECT_COLOR_BIT,1,1);
    firstDraw=0;
   }
   if(detail){
    resolve_pair(&resolve,cmd,target,face==2?16:idx,detailEyes,x+box.left,top+box.top,stride,
                 box.width,offset,tile,box.left,box.top);
   }else{
    VkImage saved=retain?history.storage.image:VK_NULL_HANDLE;
    int slot=retain?history_slot(face,primary):0;
    pair_layout(cmd,eye,saved,slot,0);
    for(int e=0;e<2;e++){
     if(retain)save_eye(cmd,&history,eye[e].image,stereo*e,slot,e,side,offset);
     int y=e*stride+top;
     project_base(cmd,eye[e].image,stereo*e,target,x,y,tile,offset,side,cells);
    }
    pair_layout(cmd,eye,saved,slot,1);
   }
   if(!detail){
    if(retain){
     history.valid|=1<<face;
     history.frame[face]=frame;history.stamp[face]=time;history.key[face]=key;
    }else history.valid&=~(1<<face);
   }
   if(face==2)scatter_ceiling(cmd,target,images[idx],n);
   if(!mask && queued){
    while(queued){
     int f=__builtin_ctz((unsigned)queued);
     queued&=~(1<<f);
     int span=face_span(f,n);
     int left=f==4||f==2?0:f<2?n:n+n/2;
     int upper=f==1||f==3?n/2:0;
     VkImage dst=f==2?ceiling.image:images[idx];
     int slot=history_slot(f,primary);
     for(int e=0;e<2;e++)project_base(cmd,history.storage.image,2*slot+e,dst,
          left,upper+e*(f==2?span:n),span,0,history.key[f]/2,65535);
     if(f==2)scatter_ceiling(cmd,dst,images[idx],n);
    }
   }
   // Wait only after recording the next face. Queue depth stays bounded
   // at one GPU submission; the shared eye targets never overlap writes.
   if(pending){
    VK(vkWaitForFences(d,1,&rt->fence,VK_TRUE,UINT64_MAX));
    VK(vkResetFences(d,1,&rt->fence));
    pending=0;
   }
   if(!mask&&!detail&&aa&&!sampled){
    sampled=1;
    // On a tracked frame, let the last base projection finish before
    // latching gaze. Otherwise its entire GPU time ages the HD position.
    // This moves the existing fence wait; pose and scene time stay fixed.
    int latchAfterBase=tracked||held;
    if(latchAfterBase){
     VK(vkEndCommandBuffer(cmd));
     REQ(submit_wait(rt));
    }
    jfloatArray latest=(*env)->CallObjectMethod(env,obj,sampleGaze);
    REQ(latest);
    float ray[3];
    (*env)->GetFloatArrayRegion(env,latest,13,3,ray);
    (*env)->DeleteLocalRef(env,latest);
    if(ray[0]!=0||ray[1]!=0||ray[2]!=0){
     if(memcmp(ray,dir,sizeof(ray)))lateUpdates++;
     memcpy(lastGaze,ray,sizeof(ray));
     lastValid=time;
     tracked=1;
     dir=lastGaze;
    }
    for(int f=0;f<6;f++){
     int span=face_span(f,n);
     boxes[f]=detail_box(f,span,span-2*guard-1,view,dir);
     if(boxes[f].width)detailMask|=1<<f;
    }
    // A late saccade may enter a retained face. Repair its underlay before
    // resolving either eye, using the same scene time and immutable pose.
    // A skipped rear face can become visible after a very large saccade.
    mask=detailMask&(reused|~drawn);
    history.valid&=~mask;
    if(latchAfterBase){
     if(detailMask){
      rt->bank^=1;
      continue;
     }
     // No valid crop: only the atlas transition remains to be recorded.
     VK(vkResetCommandBuffer(cmd,0));
     VK(vkBeginCommandBuffer(cmd,&begin));
    }
   }
   if(!mask&&(detail||!detailMask))barrier(cmd,images[idx],VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,VK_ACCESS_TRANSFER_WRITE_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,0,VK_IMAGE_ASPECT_COLOR_BIT,1,1);
   VK(vkEndCommandBuffer(cmd));
   if(!mask&&(detail||!detailMask)){
    REQ(submit_wait(rt));
   }else{
    VkSubmitInfo submit={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cmd};
    VK(vkQueueSubmit(queue,1,&submit,rt->fence));
    pending=1;
   }
   rt->bank^=1;
   }
  }
  initialized[idx]=1;
  if(diagnosing&&!dumped&&!stereo&&frame>=8){
   if(pending){VK(vkWaitForFences(d,1,&rt->fence,VK_TRUE,UINT64_MAX));VK(vkResetFences(d,1,&rt->fence));pending=0;}
   for(int e=0;e<2;e++){
    char color[32],depth[32];
    snprintf(color,sizeof(color),"hd-e%d",e);
    snprintf(depth,sizeof(depth),"depth-hd-e%d",e);
    if(gaze[e].image)dump_layer(env,obj,saveLayer,rt,gaze[e].image,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,VK_IMAGE_ASPECT_COLOR_BIT,high,high,0,color);
    dump_layer(env,obj,saveLayer,rt,rt->eyes[e].depth.image,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,VK_IMAGE_ASPECT_DEPTH_BIT,high,high,1,depth);
   }
   dumped=1;
   LOG("diag layers ready");
  }
  VkPresentInfoKHR present={.sType=VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,.swapchainCount=1,.pSwapchains=&swap,.pImageIndices=&idx};
  VK(vkQueuePresentKHR(queue,&present));
  if(!frame)(*env)->CallVoidMethod(env,obj,first);
  // Pace only the content layer. The compositor and wrist controls have
  // their own cadence. Wait before acquiring or sampling the next pose.
  float alignment=dir[0]*restRay[0]+dir[1]*restRay[1]+dir[2]*restRay[2];
  if(!stable||alignment<.99985f){
   memcpy(restRay,dir,sizeof(restRay));
   stillSince=time;
  }
  int resting=stable>=6 && time-stillSince>.65f;
  if(resting||thermal>=2){
   struct timespec end;clock_gettime(CLOCK_MONOTONIC,&end);
   float ms=(end.tv_sec-now.tv_sec)*1000.f+(end.tv_nsec-now.tv_nsec)*1e-6f;
   // Keep headroom when resting. Back off further if Android reports
   // moderate or severe thermal pressure, never by reducing sample density.
   float gap=resting?fmaxf(1000.f/30.f-ms,fminf(6.f,.10f*ms)):0.f;
   if(thermal>=2)gap=fmaxf(gap,fminf(20.f,ms*(thermal>=3?.30f:.12f)));
   if(gap>.25f)nanosleep(&(struct timespec){0,(long)(gap*1e6f)},NULL);
  }
  if(frame%30==0)LOG("Stage frame %d time %.2f primary %d height %.3f gaze %d crops %d moved %d cache %d skipped %d late %d static %d",frame,time,primary,head[1],tracked,crops,moved,hits,skipped,lateUpdates,staticHits);
 }
 result=0;
cleanup:
 if(d){
  vkDeviceWaitIdle(d);
  destroy_resolve(&resolve,d);
  if(rt){
   for(int e=0;e<2;e++){
    destroy_eye(rt,&rt->eyes[e]);
    if(stereo)vkDestroyImageView(d,eye[e].view,0);else drop_image(rt,&eye[e]);
    drop_image(rt,&gaze[e]);
   }
   drop_image(rt,&history.storage);
   drop_image(rt,&ceiling);
   drop_image(rt,&layered);
   vk_runtime_destroy(rt);
  }
  vkDestroyFence(d,acquired,0);vkDestroySwapchainKHR(d,swap,0);vkDestroyDevice(d,0);
 }
 if(surf)vkDestroySurfaceKHR(inst,surf,0);
 if(inst)vkDestroyInstance(inst,0);
 ANativeWindow_release(window);
 return result;
}
