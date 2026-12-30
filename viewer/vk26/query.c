#include "vulkan.h"
#include <stdio.h>
#include <stdlib.h>
void _start(void){
 VkInstance inst; VkPhysicalDevice gpu; uint32_t n=1;
 VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.apiVersion=VK_API_VERSION_1_2};
 VkInstanceCreateInfo ci={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app};
 if(vkCreateInstance(&ci,0,&inst)||vkEnumeratePhysicalDevices(inst,&n,&gpu))exit(1);
 VkPhysicalDeviceFragmentShadingRateFeaturesKHR r={VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR};
 VkPhysicalDeviceFeatures2 f={VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,&r};
 vkGetPhysicalDeviceFeatures2(gpu,&f);
 VkPhysicalDeviceFragmentShadingRatePropertiesKHR prop={VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_PROPERTIES_KHR};
 VkPhysicalDeviceProperties2 p={VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,&prop};
 vkGetPhysicalDeviceProperties2(gpu,&p);
 printf("attachment %u pipeline %u tile %u-%u max %u %u\n",r.attachmentFragmentShadingRate,r.pipelineFragmentShadingRate,prop.minFragmentShadingRateAttachmentTexelSize.width,prop.maxFragmentShadingRateAttachmentTexelSize.width,prop.maxFragmentSize.width,prop.maxFragmentSize.height);
 exit(0);}
