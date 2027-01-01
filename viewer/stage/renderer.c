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
// The atlas is world locked. Only discard a cell if every point in it
// is outside the guarded cone. Retain the rear margin during head motion.
// Bound the affine dot product at its maximal corner in each UV cell.
static uint64_t visible_cells(int face,const float *head,int side,int offset,float limit,VkRect2D *clip){
 const int *axis=axes[face];
 float dx=component(head+6,axis[0]),dy=-component(head+6,axis[1]);
 float z=face_depth(face,head);
 int grid=cell_grid(side);
 uint64_t mask=0;
 int x0=36,x1=0,y0=36,y1=0;
 for(int j=0;j<grid;j++)for(int i=0;i<grid;i++){
  // During fast turns retain the original coarse cell's full safety margin.
  int step=limit<0?grid/4:1;
  float x=cell_pos((i/step+(dx>0))*step,grid)/18.f-1.f;
  float y=cell_pos((j/step+(dy>0))*step,grid)/18.f-1.f;
  if(z+dx*x+dy*y<limit)continue;
  mask|=UINT64_C(1)<<(j*grid+i);
  if(cell_pos(i,grid)<x0)x0=cell_pos(i,grid);
  if(cell_pos(i+1,grid)>x1)x1=cell_pos(i+1,grid);
  if(cell_pos(j,grid)<y0)y0=cell_pos(j,grid);
  if(cell_pos(j+1,grid)>y1)y1=cell_pos(j+1,grid);
 }
 if(!mask)return 0;
 // Retain the original viewport, projection and derivatives. Expand the
 // rendered area past the blit taps and align it to full shading-rate tiles.
 int l=x0?(offset+side*x0/36-4)&~15:offset;
 int t=y0?(offset+side*y0/36-4)&~15:offset;
 int r=x1<36?(offset+side*x1/36+19)&~15:offset+side;
 int b=y1<36?(offset+side*y1/36+19)&~15:offset+side;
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

#include "gaze_plane.h"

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
 VkRuntime *rt=0;Image eye[2]={0},gaze[2]={0},layered={0};Resolve resolve={0};
 VkQueryPool timings=VK_NULL_HANDLE;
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
 const int high=2688;
 const int faceSize=n/2;
 if(aa)sc.imageUsage|=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
 VK(vkCreateSwapchainKHR(d,&sc,0,&swap));
 VkImage images[16];count=16;VK(vkGetSwapchainImagesKHR(d,swap,&count,images));
 VkFenceCreateInfo fc={VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};VK(vkCreateFence(d,&fc,0,&acquired));
 jclass early=(*env)->GetObjectClass(env,obj);
 jmethodID diagnose=(*env)->GetMethodID(env,early,"diagnose","()Z");
 jmethodID saveLayer=(*env)->GetMethodID(env,early,"saveLayer","(Ljava/nio/ByteBuffer;IIILjava/lang/String;)V");
 int diagnosing=diagnose&&(*env)->CallBooleanMethod(env,obj,diagnose);
 jmethodID probeMethod=(*env)->GetMethodID(env,early,"renderProbe","()I");
 REQ(probeMethod);
 int probe=(*env)->CallIntMethod(env,obj,probeMethod);
 // The base is already in the atlas/history before any independent HD
 // draw. Only layer inspection needs both intermediate images to persist.
 int separate=diagnosing && aa && !stereo;
 Image *detailEyes=separate?gaze:eye;
 vk_stage_keep_depth(diagnosing);
 REQ(vk_runtime_create(&rt,gpu,d,queue,family,fmt,rates,stereo));
 rt->stage_output=1;
 // Up to six base faces, six late repairs and one stereo detail pass.
 enum { MAX_PAIRS=13 };
 uint32_t bits=q[family].timestampValidBits;
 if(bits){
  VkQueryPoolCreateInfo pool={.sType=VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
      .queryType=VK_QUERY_TYPE_TIMESTAMP,.queryCount=3*MAX_PAIRS};
  if(vkCreateQueryPool(d,&pool,NULL,&timings)!=VK_SUCCESS)timings=VK_NULL_HANDLE;
 }
 double gpuMs[4]={0};
 int samples=0;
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
 char marker[64];
 snprintf(marker,sizeof(marker),"vk/%s/static",scene);
 AAsset *asset=AAssetManager_open(AAssetManager_fromJava(env,assets),marker,0);
 int onDemand=asset && !diagnosing && !probe,hold=0;
 if(asset)AAsset_close(asset);
 LOG("Stage on demand=%d",onDemand);
 REQ(aa && create_resolve(&resolve,rt,AAssetManager_fromJava(env,assets),detailEyes,size,images,count));
 LOG("Stage gaze SSAA=%d AF=%.0f atlas=%ux%u images=%u",aa,af,size.width,size.height,count);
 jclass clazz=(*env)->GetObjectClass(env,obj);
 jmethodID pose=(*env)->GetMethodID(env,clazz,"pose","()[F"),first=(*env)->GetMethodID(env,clazz,"firstFrame","()V");
 jmethodID active=(*env)->GetMethodID(env,clazz,"awaitActive","(I)I");
 jmethodID sampleGaze=(*env)->GetMethodID(env,clazz,"lateDirection","()[F");
 jmethodID thermalLevel=(*env)->GetMethodID(env,clazz,"thermalLevel","()I");
 jmethodID place=(*env)->GetMethodID(env,clazz,"placePlane","(IFFFFFFF)Z");
 REQ(place&&pose&&first&&active&&sampleGaze&&thermalLevel);
 if(aa && !make_image(rt,BASE_LIMIT,BASE_LIMIT,1,1,HISTORY_LAYERS,3,fmt,usage|VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                      VK_IMAGE_ASPECT_COLOR_BIT,&history.storage))drop_image(rt,&history.storage);
 LOG("independent stereo base=%d",history.storage.image!=VK_NULL_HANDLE);
 VkCommandBuffer cmd=rt->cmd;VkCommandBufferBeginInfo begin={VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
 VK(vkBeginCommandBuffer(cmd,&begin));
 if(history.storage.image)barrier(cmd,history.storage.image,VK_IMAGE_LAYOUT_UNDEFINED,
     VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,0,VK_ACCESS_TRANSFER_READ_BIT,VK_IMAGE_ASPECT_COLOR_BIT,1,HISTORY_LAYERS);
 for(int e=0;e<2-stereo;e++){
  // Upload once before the first frame. Reuse the staging allocation
  // only after the initialization fence. Both eyes have the same rate map.
  Eye *dst=&rt->eyes[e];
  if(dst->full_rate_fb){
   VkImage map=dst->full_rate_map.image;
   unsigned w=dst->rate.width,h=dst->rate.height;
   uint8_t *tiles=dst->tiles.mapped;
   // The feather is rectangular, not radial. Cover its maximum motion
   // stretch, resolve taps and the half-tile rounding at each edge.
   float core=.295f/(1.f-.065f)+3.f/high+.5f/fminf(w,h);
   for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
    float u=fabsf((x+.5f)/w-.5f),v=fabsf((y+.5f)/h-.5f);
    float edge=sqrtf(u*u+v*v);
    tiles[y*w+x]=(edge<.36f || fmaxf(u,v)<=core)?0:(edge<.42f && rt->stage_half_rate?4:5);
   }
   if(stereo)memcpy(tiles+w*h,tiles,w*h);
   VkBufferImageCopy upload={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1+stereo},
                            .imageExtent={w,h,1}};
   barrier(cmd,map,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
           0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_IMAGE_ASPECT_COLOR_BIT,1,1+stereo);
   vkCmdCopyBufferToImage(cmd,dst->tiles.buffer,map,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&upload);
   barrier(cmd,map,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_FRAGMENT_SHADING_RATE_ATTACHMENT_OPTIMAL_KHR,
           VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_FRAGMENT_SHADING_RATE_ATTACHMENT_READ_BIT_KHR,VK_IMAGE_ASPECT_COLOR_BIT,1,1+stereo);
  }
  barrier(cmd,eye[e].image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,0,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_IMAGE_ASPECT_COLOR_BIT,1,1+stereo);
  if(gaze[e].image)barrier(cmd,gaze[e].image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,0,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_IMAGE_ASPECT_COLOR_BIT,1,1);
 }
 VK(vkEndCommandBuffer(cmd));REQ(submit_wait(rt));
 VkCommandBuffer commands[2]={cmd};
 VkCommandBufferAllocateInfo alloc={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
  .commandPool=rt->pool,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};
 VK(vkAllocateCommandBuffers(d,&alloc,commands+1));
 int primary=4,cached=-1,hits=0,skipped=0,stable=0,crops=0,moved=0;
 int lastSide[6]={0},fixedBase[6]={0};
 GazePlane plane={.slot=-1};
 int slotForImage[16]={0};
 float worstDot=1;
 float motion[3]={1,0,0},lastRay[3]={0},lastTime=-1;
 float lastMove=-1.f;
 float previousLook[3]={0};
 float lastGaze[3]={0},lastForward[3]={0},lastValid=-1;
 int lateUpdates=0,thermal=0,staticHeld=0,staticHits=0,dumped=0;
 int bakedMove=-1;
 float nextThermal=0,stillSince=0,restRay[3]={0};
 float workMs=0,blockMs=0;
 float backgroundMs=0;
 int clipped=0;
 float anchor[16]={0};
 float far=fmaxf(4000,vk_runtime_far(rt));
 // Content belongs to a particular acquired image, not the last presented one.
 float updated[16][6]={{0}};
 // Only the 512px rear tier (4x4) can reuse a partial atlas face by age.
 uint16_t rearCells[16][6]={{0}};
 int initialized[16]={0};
 struct timespec start,now;clock_gettime(CLOCK_MONOTONIC,&start);
 for(int frame=0;;frame++){
  // Target 25% measured GPU time only for a stationary background.
  // Stay near 12-15 Hz even under contention; Java polls motion every 6 ms.
  int periodMs=(int)fminf(84.f,fmaxf(67.f,4.f*backgroundMs+.5f));
  int state=(*env)->CallIntMethod(env,obj,active,hold?0:periodMs);
  if(!state)break;
  if(state!=2)backgroundMs=0;
  rt->stage_queries=(state==2 || (probe&1))?timings:VK_NULL_HANDLE;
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
  if(tracked){
   memcpy(lastGaze,head+13,sizeof(lastGaze));
   memcpy(lastForward,head+6,sizeof(lastForward));
   lastValid=time;
  }
  // A blink can be bridged only while the head remains aligned. Do not
  // leave a world-space high resolution patch behind during a turn.
  float gazeAlignment=0;
  for(int i=0;i<3;i++)gazeAlignment+=head[6+i]*lastForward[i];
  int held=!tracked&&time-lastValid<.1f&&gazeAlignment>.9994f;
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
  if(!cache || stable==2)staticHeld=0;
  uint32_t pairs=0,basePairs=0;
  int reused=0,queued=0;
  uint64_t queuedCells[6]={0};
  int coarse=0;
  float lateHead[3];
  rt->stage_frame=(uint32_t)frame;
  int firstDraw=1,mask=(1<<6)-1,pending=0;
  // Finish the cube before latching a single gaze plane for both eyes.
  int detailMask=0,sampled=0,drawn=mask;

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
    mask=1<<primary;
   }
   while(mask){
   // The primary is always a live draw. Batch all retained stereo pairs
   // into its command buffer instead of submitting and fencing each blit.
   unsigned others=mask&~(1u<<primary);
   int face=__builtin_ctz(!detail && others?others:(unsigned)mask);
   float dot=component(head+6,axes[face][2]);
   mask&=~(1<<face);
   cmd=rt->cmd=commands[rt->bank];

   int tile=faceSize,visible=tile-2*guard-1;
   VkImage target=images[idx];
   int x=(face%3)*tile,top=(face/3)*tile,stride=n;
   // The independent plane owns the high frequencies. The cube is only
   // a backdrop and has the same sampling budget on all six faces.
   // Hysteresis can keep the old primary across a seam. Draw the current
   // winner at repair quality once, keeping late repair for actual eye jumps.
   float w=component(dir,axes[face][2]);
   int side=high;
   if(!detail){
    side=base_side(lastSide[face],dot,sampled||face==primary||face==best);
    lastSide[face]=side;
    fixedBase[face]=fixed_base_rate(fixedBase[face],w,dot,side);
    if(side<1536)coarse|=1<<face;
   }
   int offset=(high-side)/2;
   // Probe only: the full-rate plane is fixed over one anchor epoch.
   // Base faces have varying VRS, scissor and extent, so never share it.
   int bakeHD=(probe&2) && detail && cache && !stereo && !rt->cache_failed;
   int refresh=!staticHeld || bakedMove!=moved;
   if(vk_static_layer(rt,bakeHD,refresh)){
    if(!refresh)staticHits++;
    bakedMove=moved;
    staticHeld=1;
   }
   rt->stage_terrain=0;
   rt->stage_detail=detail;
   rt->full_rate=detail || fixedBase[face];
   // Match the higher-density neighbour along the common edge.
   rt->edge_band=0;
   if(!detail && side<1536 && face!=primary){
    for(int k=0;k<2;k++){
     int axis=axes[face][k]*(k?-1:1);
     if(abs(axis)==abs(axes[primary][2])){
      int edge=2*k+(axis==axes[primary][2]);
      rt->edge_band=(side<<2)|edge;
     }
    }
   }
   rt->stage_clip=(VkRect2D){0};
   // Resolve rejects the outer .005 of the HD plane before reading it.
   // At 2688 px this leaves 13 px; keep five for taps and helper lanes.
   if(detail)rt->stage_clip=(VkRect2D){{8,8},{high-16,high-16}};
   uint64_t fullCells=cell_grid(side)==8?UINT64_MAX:UINT16_MAX,cells=fullCells;
   // Never reuse any surface that can touch the high resolution layer.
   // Near a seam all contributing projections update in the same epoch.
   int retain=!detail && !sampled && cache && face!=primary && side<=BASE_LIMIT &&
              w<.36f && dot<.55f;
   int key=side*2+rt->full_rate;
   int replay=retain && (history.valid&(1<<face)) && history.key[face]==key &&
              frame-history.frame[face]<3 && (frame+face)%3!=0 &&
              time-history.stamp[face]<.18f;
   if(!detail){
    if(!sampled && initialized[idx] && face!=primary && face!=best){
     // Re-evaluate coverage instead of periodically painting invisible cells.
     // The primary is processed last, so it always drains queued blits.
     VkRect2D bounds={0};
     cells=visible_cells(face,head,side,offset,limitDot,&bounds);
     float ttl=dot<-.55f?1.f:dot<-.43f?.25f:0.f;
     if(!cells || (side==512 && ttl>0 && time-updated[idx][face]<ttl &&
                   (cells&rearCells[idx][face])==cells)){
      skipped++;
      drawn&=~(1<<face);
      continue;
     }
     rt->stage_clip=bounds;
    }
    updated[idx][face]=time;
    rearCells[idx][face]=cells==fullCells?UINT16_MAX:side==512?(uint16_t)cells:0;
    if(replay && (cells&~history.coverage[face]))replay=0;
    queuedCells[face]=cells;
    clipped+=__builtin_popcountll(fullCells^cells);
   }
   if(detail)crops++;
   if(replay){
    queued|=1<<face;
    reused|=1<<face;
    hits++;
    continue;
   }
   if(rt->stage_queries){
    REQ(pairs<MAX_PAIRS);
    rt->stage_query=3*pairs++;
    if(!detail)basePairs++;
   }
   for(int e=0;e<2;e++){
    float p[3],m[16],physical[3];
    for(int a=0;a<3;a++){
     float delta=(e-.5f)*ipd*view[3+a];
     p[a]=view[a]+delta;
     physical[a]=view[9+a]+delta;
    }
    if(detail)plane_matrix(m,&plane,p,physical,far);
    else face_matrix(m,face,p,far,physical,head[12],(float)visible/tile);
    // Keep a rendered guard texel around upscaled views for bilinear taps.
    if(!detail && side<tile)for(int c=0;c<4;c++)for(int r=0;r<2;r++)m[4*c+r]*=(side-4.f)/side;
    // An off-axis face must not get a second full-rate spot at its center.
    // Project the actual gaze even beyond the face, retaining the soft edge
    // of the high-rate region at seams. The detail pass is always full rate.
    float focus[]={-1.f,-1.f,tracked?0.f:-1.f};
    if(!detail&&w>.1f)for(int r=0;r<2;r++){
     float projected=(m[r]*dir[0]+m[4+r]*dir[1]+m[8+r]*dir[2])/w;
     focus[r]=.5f+.5f*(float)side/high*fminf(3.f,fmaxf(-3.f,projected));
    }
    REQ(vk_runtime_draw(rt,e,detail&&separate,(VkExtent2D){side,side},m,p,view,time,night?1.f:0.f,1,1,focus));
   }
   // The runtime leaves the stereo command buffer open in Stage mode.
   if(rt->stage_queries)vkCmdWriteTimestamp(cmd,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,rt->stage_queries,rt->stage_query+1);
   if(firstDraw){
    barrier(cmd,images[idx],initialized[idx]?VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_IMAGE_ASPECT_COLOR_BIT,1,1);
    firstDraw=0;
   }
   if(detail){
    resolve_pair(&resolve,cmd,target,idx,detailEyes,tile,plane.slot,
                 !initialized[idx] || slotForImage[idx]!=plane.slot,motion);
    slotForImage[idx]=plane.slot;
   }else{
    VkImage saved=retain?history.storage.image:VK_NULL_HANDLE;
    int slot=saved?history_slot(face,primary):0;
    pair_layout(cmd,eye,saved,slot,0);
    for(int e=0;e<2;e++){
     if(saved)save_eye(cmd,&history,eye[e].image,stereo*e,slot,e,side,offset,rt->stage_clip);
     int y=e*stride+top;
     project_base(cmd,eye[e].image,stereo*e,target,x,y,tile,offset,side,cells);
    }
    pair_layout(cmd,eye,saved,slot,1);
   }
   if(!detail){
    if(retain){
     history.valid|=1<<face;history.coverage[face]=cells;
     history.frame[face]=frame;history.stamp[face]=time;history.key[face]=key;
    }else history.valid&=~(1<<face);
   }
   if(!mask && queued){
    while(queued){
     int f=__builtin_ctz((unsigned)queued);
     queued&=~(1<<f);
     int span=faceSize;
     int left=(f%3)*span,upper=(f/3)*span;
     int slot=history_slot(f,primary);
     for(int e=0;e<2;e++)project_base(cmd,history.storage.image,2*slot+e,images[idx],
          left,upper+e*n,span,0,history.key[f]/2,queuedCells[f]);
    }
   }
   if(rt->stage_queries)vkCmdWriteTimestamp(cmd,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,rt->stage_queries,rt->stage_query+2);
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
    float ray[6];
    (*env)->GetFloatArrayRegion(env,latest,0,6,ray);
    (*env)->DeleteLocalRef(env,latest);
    if(ray[0]!=0||ray[1]!=0||ray[2]!=0){
     if(memcmp(ray,dir,sizeof(lastGaze)))lateUpdates++;
     memcpy(lastGaze,ray,sizeof(lastGaze));
     memcpy(lastForward,ray+3,sizeof(lastForward));
     lastValid=time;
     tracked=1;
     dir=lastGaze;
    }else{
     float alignment=0;
     for(int i=0;i<3;i++)alignment+=ray[3+i]*lastForward[i];
     if((!held&&!tracked)||alignment<.9994f){
      memcpy(lateHead,ray+3,sizeof(lateHead));
      if(memcmp(lateHead,dir,sizeof(lateHead)))lateUpdates++;
      dir=lateHead;
     }
    }
    // Re-anchor only on the inactive plane. Its partner remains fixed
    // until the new texture is submitted. Both eyes use the same transform.
    float shift=0;
    for(int i=0;i<3;i++){float v=view[9+i]-plane.origin[i];shift+=v*v;}
    if(!gaze_inside_core(&plane,view,dir,ipd) ||
       ((dot3(dir,plane.axis[2])<.9994f || shift>.04f) && time-lastMove>.055f)){
     if(aim_plane(env,obj,place,&plane,dir,view+9)){lastMove=time;moved++;}
     else REQ(plane.slot>=0);
    }
    // Angular speed in the current plane basis, independent of frame rate.
    // Ignore jitter and discard stale velocity after pause or tracking loss.
    float dt=time-lastTime;
    if(lastTime>=0 && dt>0 && dt<.15f){
     float dx=dot3(dir,plane.axis[0])-dot3(lastRay,plane.axis[0]);
     float dy=dot3(dir,plane.axis[1])-dot3(lastRay,plane.axis[1]);
     float len=sqrtf(dx*dx+dy*dy);
     float speed=len/dt;
     if(speed>.18f){motion[0]=dx/len;motion[1]=dy/len;}
     float target=.065f*fminf(1.f,fmaxf(0.f,(speed-.18f)/.65f));
     motion[2]+=(target-motion[2])*fminf(1.f,dt/.075f);
    }else motion[2]=0;
    memcpy(lastRay,dir,sizeof(lastRay));
    lastTime=time;
    worstDot=fminf(worstDot,dot3(dir,plane.axis[2]));
    // A late saccade can uncover a cached background. Repair the new
    // primary and its seam neighbour before drawing the single gaze pass.
    int latePrimary=primary;
    for(int f=0;f<6;f++)if(component(dir,axes[f][2])>component(dir,axes[latePrimary][2]))latePrimary=f;
    for(int f=0;f<6;f++)if(component(dir,axes[f][2])>.4f)detailMask|=1<<f;
    mask=detailMask&(reused|~drawn);
    mask|=coarse&(1<<latePrimary);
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
   int presenting=!mask&&(detail||!detailMask);
   if(presenting){
    barrier(cmd,images[idx],VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,VK_ACCESS_TRANSFER_WRITE_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,0,VK_IMAGE_ASPECT_COLOR_BIT,1,1);
   }
   VK(vkEndCommandBuffer(cmd));
   if(presenting){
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
  // The final submit fence already covers all pairs. Never wait for queries.
  if(rt->stage_queries){
   uint64_t ticks[3*MAX_PAIRS];
   uint64_t valid=UINT64_MAX>>(64-bits);
   if(vkGetQueryPoolResults(d,rt->stage_queries,0,3*pairs,sizeof(ticks),ticks,sizeof(*ticks),VK_QUERY_RESULT_64_BIT)==VK_SUCCESS){
    double total=0;
    for(uint32_t i=0;i<pairs;i++)for(int k=0;k<2;k++){
     uint64_t elapsed=(ticks[3*i+k+1]-ticks[3*i+k])&valid;
     double duration=elapsed*properties.properties.limits.timestampPeriod*1e-6;
     total+=duration;
     if(probe&1)gpuMs[2*(i>=basePairs)+k]+=duration;
    }
    // Filter contention spikes. No CPU wait or swapchain acquisition time
    // enters this estimate. Drop it immediately on focus or missing data.
    if(state==2){
     float cost=fminf(42.f,total);
     backgroundMs=backgroundMs>0?backgroundMs+.15f*(cost-backgroundMs):cost;
    }
    if((probe&1) && ++samples==30){
     LOG("Stage GPU frame=%d base=%.3f blit=%.3f hd=%.3f resolve=%.3f ms static=%d",frame,
         gpuMs[0]/samples,gpuMs[1]/samples,gpuMs[2]/samples,gpuMs[3]/samples,staticHits);
     memset(gpuMs,0,sizeof(gpuMs));samples=0;
    }
   }else backgroundMs=0;
  }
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
  // The compositor retains the last complete stereo atlas. Never park
  // during a blink, a moving feather, or before the HD plane is current.
  hold=onDemand && resting && frame>=count && !held && motion[2]<.0001f &&
       plane.slot>=0 && gaze_inside_core(&plane,view,dir,ipd);
  struct timespec end;clock_gettime(CLOCK_MONOTONIC,&end);
  float ms=(end.tv_sec-now.tv_sec)*1000.f+(end.tv_nsec-now.tv_nsec)*1e-6f;
  workMs=(!resting || workMs==0)?ms:workMs+.15f*(ms-workMs);
  blockMs+=ms;
  if(!hold && (resting||thermal>=2)){
   // Keep headroom when resting. Back off further if Android reports
   // moderate or severe thermal pressure, never by reducing sample density.
   // Estimate duty from the fenced render interval. Only a settled view
   // may give up its 30 Hz idle cap, down to 24 Hz. Never lengthen an
   // already slow frame beyond the normal reserve or apply this budget while turning or scanning.
   float period=1000.f/30.f;
   if(resting && time-stillSince>1.5f)
    period=fminf(1000.f/24.f,fmaxf(period,workMs/.75f));
   float gap=resting?fmaxf(period-ms,fminf(6.f,.10f*ms)):0.f;
   if(thermal>=2)gap=fmaxf(gap,fminf(20.f,ms*(thermal>=3?.30f:.12f)));
   if(gap>.25f)nanosleep(&(struct timespec){0,(long)(gap*1e6f)},NULL);
  }
  if(frame%30==0){
   if(state==2)LOG("Stage background gpu_ms=%.2f period_ms=%d",backgroundMs,periodMs);
   LOG("Stage frame %d time %.2f primary %d height %.3f gaze %d crops %d moved %d cache %d skipped %d late %d static %d work_ms %.2f clipped %d plane %d min_dot %.6f",frame,time,primary,head[1],tracked,crops,moved,hits,skipped,lateUpdates,staticHits,blockMs/(frame?30:1),clipped,plane.slot,worstDot);
   blockMs=0;worstDot=1;
  }
 }
 result=0;
cleanup:
 if(d){
  vkDeviceWaitIdle(d);
  destroy_resolve(&resolve,d);
  if(rt){
   if(timings)vkDestroyQueryPool(d,timings,NULL);
   for(int e=0;e<2;e++){
    destroy_eye(rt,&rt->eyes[e]);
    if(stereo)vkDestroyImageView(d,eye[e].view,0);else drop_image(rt,&eye[e]);
    drop_image(rt,&gaze[e]);
   }
   drop_image(rt,&history.storage);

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
