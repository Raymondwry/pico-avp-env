from pathlib import Path
s=Path('vk29/panel.c').read_text().replace('VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_B8G8R8A8_SRGB','VK_FORMAT_B8G8R8A8_SRGB, VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM')
s=s.replace('    int alpha = 0;', '''    int capture=(*e)->GetBooleanField(e,obj,(*e)->GetFieldID(e,cls,"capture","Z"));
    int alpha = 0;''').replace('XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT, fmt','XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | ((capture && fmt==VK_FORMAT_B8G8R8A8_SRGB)?XR_SWAPCHAIN_USAGE_TRANSFER_SRC_BIT:0), fmt')
s=s.replace('                for(int i=0;i<2;i++) CHECK(xrRelease', '''                if (!submitted && capture) vk_runtime_capture(runtime,e,obj);
                for(int i=0;i<2;i++) CHECK(xrRelease''')
s=s.replace('            if ((*e)->GetBooleanField(e, obj, (*e)->GetFieldID(e, cls, "capture", "Z")))\n                vk_runtime_capture(runtime, e, obj);','')
Path('xr.c').write_text(s)
s=Path('vk29/srgb.c').read_text().replace('VkFramebuffer scene_fb, graph_fb;', 'VkFramebuffer scene_fb, graph_fb, direct[8], directGraph[8]; VkImage images[8], rendered;').replace('int rates; Buffer global','int direct; int rates; Buffer global').replace('rt->swap_format = swap_format;', 'rt->swap_format = swap_format; rt->direct=swap_format==VK_FORMAT_B8G8R8A8_SRGB; LOG("direct sRGB %d",rt->direct);')
s=s.replace('    VkAttachmentReference color_ref', '    if(rt->direct)scene_attachments[0].finalLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;\n    VkAttachmentReference color_ref',1)
s=s.replace('    VkRenderPassCreateInfo graph_rp','    if(rt->direct)graph_attachments[0].initialLayout=graph_attachments[0].finalLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;\n    VkRenderPassCreateInfo graph_rp')
s=s.replace('    if (eye->views) {','''    for(int i=0;i<8;i++){
        if(eye->direct[i])vkDestroyFramebuffer(rt->device,eye->direct[i],NULL);
        if(eye->directGraph[i])vkDestroyFramebuffer(rt->device,eye->directGraph[i],NULL);
    }
    if (eye->views) {''')
s=s.replace('if (!make_image(rt, width, height, 1, 1, 1, 0, VK_FORMAT_B8G8R8A8_SRGB','if (!rt->direct && !make_image(rt, width, height, 1, 1, 1, 0, VK_FORMAT_B8G8R8A8_SRGB')
for var in ['scene_fb','graph_fb']:
 s=s.replace('if (vkCreateFramebuffer(rt->device, &'+var,'if (!rt->direct && vkCreateFramebuffer(rt->device, &'+var)
s=s.replace('        VkFramebufferCreateInfo fb = { .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, .renderPass = rt->post_pass', '''        if(rt->direct){
            dst->images[i]=images[i];scene_views[0]=dst->views[i];
            if(vkCreateFramebuffer(rt->device,&scene_fb,NULL,&dst->direct[i])!=VK_SUCCESS ||
               vkCreateFramebuffer(rt->device,&graph_fb,NULL,&dst->directGraph[i])!=VK_SUCCESS)return 0;
            continue;
        }
        VkFramebufferCreateInfo fb = { .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, .renderPass = rt->post_pass''')
s=s.replace('    VkDescriptorImageInfo info = { .sampler = rt->post_sampler','    if(rt->direct)return 1;\n    VkDescriptorImageInfo info = { .sampler = rt->post_sampler')
s=s.replace('.framebuffer = dst->scene_fb,','.framebuffer = rt->direct?dst->direct[image_index]:dst->scene_fb,').replace('.framebuffer = dst->graph_fb,','.framebuffer = rt->direct?dst->directGraph[image_index]:dst->graph_fb,')
s=s.replace('    VkMemoryBarrier sample =', '''    if(rt->direct){
        dst->rendered=dst->images[image_index];
        return !eye || (vkEndCommandBuffer(rt->cmd)==VK_SUCCESS && submit_wait(rt));
    }
    VkMemoryBarrier sample =''')
s=s.replace('{ 0.02f, 0.03f, 0.05f, 1 }','{ 0.02f, 0.03f, 0.05f, alpha }')
s=s.replace('    VkPipelineFragmentShadingRateStateCreateInfoKHR rate=', '    if(rt->direct)blend_attachment.colorWriteMask=7; // Preserve the immersion alpha from the clear.\n    VkPipelineFragmentShadingRateStateCreateInfoKHR rate=')
s=s.replace('    barrier(rt->cmd, eye->color.image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,','''    VkImage source=rt->direct?eye->rendered:eye->color.image;
    VkImageLayout layout=rt->direct?VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier(rt->cmd, source, layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,''').replace('vkCmdCopyImageToBuffer(rt->cmd, eye->color.image','vkCmdCopyImageToBuffer(rt->cmd, source').replace('    VkMemoryBarrier host =','    barrier(rt->cmd,source,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,layout,VK_ACCESS_TRANSFER_READ_BIT,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_IMAGE_ASPECT_COLOR_BIT,1,1);\n    VkMemoryBarrier host =')
Path('vk_rt.c').write_text(s)
