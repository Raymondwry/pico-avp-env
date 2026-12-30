from pathlib import Path
def get(n):return Path('vk26',n).read_text()
def save(n,s):Path(n).write_text(s)
save('AndroidManifest.xml',get('AndroidManifest.xml').replace('"25"','"26"').replace('0.25','0.26'))
def sig(s):return s.replace('VkFormat swap_format)', 'VkFormat swap_format, int rates)')
save('vk_rt.h',sig(get('vk_rt.h')))
s=sig(get('vk_rt.c')).replace('Image color, depth;', 'Image color, depth, rate;').replace('Buffer global, view,','int rates; Buffer global, view,').replace('int vk_runtime_create(', '#include "rate26.h"\nint vk_runtime_create(').replace('rt->gpu = gpu;', 'rt->rates=rates; rt->gpu = gpu;')
for n in ['scene','graph']:
 s=s.replace(f'if (vkCreateRenderPass(device, &{n}_rp',f'if (rates ? !rate_pass(device,{n}_attachments,{int(n=="scene")},&rt->{n}_pass) : vkCreateRenderPass(device, &{n}_rp')
for n in ['variant','graph']:
 call=f'return vkCreateGraphicsPipelines(rt->device, VK_NULL_HANDLE, 1, &info, NULL, &{n}->pipeline)'
 s=s.replace(call,'''VkPipelineFragmentShadingRateStateCreateInfoKHR rate={VK_STRUCTURE_TYPE_PIPELINE_FRAGMENT_SHADING_RATE_STATE_CREATE_INFO_KHR,info.pNext,{1,1},{VK_FRAGMENT_SHADING_RATE_COMBINER_OP_KEEP_KHR,VK_FRAGMENT_SHADING_RATE_COMBINER_OP_REPLACE_KHR}};
    if(rt->rates)info.pNext=&rate;
    '''+call)
s=s.replace('drop_image(rt, &eye->depth);','drop_image(rt, &eye->depth); drop_image(rt,&eye->rate);').replace('VkImageView scene_views[2] = { dst->color.view, dst->depth.view };','if(rt->rates&&!rate_image(rt,dst))return 0;\n    VkImageView scene_views[3] = { dst->color.view, dst->depth.view,dst->rate.view };').replace('.attachmentCount = 2, .pAttachments = scene_views','.attachmentCount = rt->rates?3:2, .pAttachments = scene_views')
s=s.replace('make_buffer(rt, 176, addr','make_buffer(rt, 512, addr').replace('memset(rt->view.mapped, 0, 176)','memset(rt->view.mapped, 0, 512)').replace('Variant *variant, uint8_t *push)', 'Variant *variant, uint8_t *push,int eye)').replace('guest(buffer->address)','guest(buffer->address+(buffer==&rt->view?256*eye:0))').replace('variant, push);','variant, push,eye);')
s=s.replace('graph_bindings[0] = (VkDescriptorSetLayoutBinding){ .binding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,','graph_bindings[0] = (VkDescriptorSetLayoutBinding){ .binding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,').replace('graph_sizes[2] = {','graph_sizes[3] = { {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,320},').replace('poolSizeCount = 2, .pPoolSizes = graph_sizes','poolSizeCount = 3, .pPoolSizes = graph_sizes').replace('make_buffer(rt, 96, VK_BUFFER_USAGE_UNIFORM','make_buffer(rt, 512, VK_BUFFER_USAGE_UNIFORM').replace('VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .pBufferInfo = &frame_info','VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .pBufferInfo = &frame_info').replace('&graph->set, 0, NULL','&graph->set, 1, &(uint32_t){256u*eye}')
i=s.index('int vk_runtime_draw(')
a,s=s[:i],s[i:]
s=s.replace('rt->view.mapped','((uint8_t*)rt->view.mapped+256*eye)').replace('graph->frame.mapped','((uint8_t*)graph->frame.mapped+256*eye)').replace('if (vkResetCommandBuffer','if (!eye && vkResetCommandBuffer',1).replace('if (vkBeginCommandBuffer','if (!eye && vkBeginCommandBuffer',1).replace('return vkEndCommandBuffer(rt->cmd) == VK_SUCCESS && submit_wait(rt);','return !eye || (vkEndCommandBuffer(rt->cmd) == VK_SUCCESS && submit_wait(rt));')
s=s.replace('memcpy((uint8_t *)rt->global.mapped','if (!eye) {\n    memcpy((uint8_t *)rt->global.mapped',1).replace('    for (uint32_t i = 0; i < rt->graph_count;', '    }\n    for (uint32_t i = 0; i < rt->graph_count;',1)
s=s.replace('    for (uint32_t i = 0; i < count; i++) {\n        Draw *draw', '    VkPipeline bound=VK_NULL_HANDLE;\n    for (uint32_t i = 0; i < count; i++) {\n        Draw *draw',1).replace('vkCmdBindPipeline(rt->cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, variant->pipeline);','if(bound!=variant->pipeline){bound=variant->pipeline;vkCmdBindPipeline(rt->cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,bound);}')
s=a+s
s=s.replace('    if (vkCreateSampler(device, &sampler_info, NULL, &rt->sampler)', '''    VkPhysicalDeviceFeatures caps; vkGetPhysicalDeviceFeatures(gpu,&caps);
    sampler_info.anisotropyEnable=caps.samplerAnisotropy;
    sampler_info.maxAnisotropy=2;
    if (vkCreateSampler(device, &sampler_info, NULL, &rt->sampler)''').replace('    sampler_info.addressModeU =','    sampler_info.anisotropyEnable=VK_FALSE;\n    sampler_info.addressModeU =')
save('vk_rt.c',s)
s=get('xr.c').replace('    float16.pNext = NULL;', '''    VkPhysicalDeviceFragmentShadingRateFeaturesKHR rate={VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR};
    query.pNext=&rate;
    vkGetPhysicalDeviceFeatures2(gpu,&query);
    VkPhysicalDeviceFragmentShadingRatePropertiesKHR props={VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_PROPERTIES_KHR};
    VkPhysicalDeviceProperties2 info2={VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,&props};
    vkGetPhysicalDeviceProperties2(gpu,&info2);
    int rates=rate.attachmentFragmentShadingRate && dev_count<32 &&
        props.maxFragmentShadingRateAttachmentTexelSize.width>=16 && props.maxFragmentShadingRateAttachmentTexelSize.height>=16 &&
        props.minFragmentShadingRateAttachmentTexelSize.width<=16 && props.minFragmentShadingRateAttachmentTexelSize.height<=16;
    if(rates)dev_names[dev_count++]=VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME;
    rate.pipelineFragmentShadingRate=rate.primitiveFragmentShadingRate=0;
    float16.pNext = rates?&rate:NULL;
    __android_log_print(4,"Horizon","stereo batch rates=%d aniso=%d",rates,features.features.samplerAnisotropy);''').replace('family, (VkFormat)fmt)', 'family, (VkFormat)fmt,rates)')
s=s.replace('                    CHECK(xrReleaseSwapchainImage(swap[i], 0));','').replace('                clock_gettime(CLOCK_MONOTONIC, &after);','                for(int i=0;i<2;i++) CHECK(xrReleaseSwapchainImage(swap[i], 0));\n                clock_gettime(CLOCK_MONOTONIC, &after);').replace('Both eye submissions wait for their fences.', 'One command buffer and one fence for both eyes.').replace('if (load > .94f || load < .72f)','if (!rates && (load > .94f || load < .72f))').replace('fmaxf(.5f, scale','fmaxf(.75f, scale')
save('xr.c',s)
