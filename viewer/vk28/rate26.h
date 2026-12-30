// Static screen-space foveation. Only the scene passes use the rate attachment.
static int rate_pass(VkDevice device, VkAttachmentDescription *src, uint32_t mask, VkRenderPass *pass) {
    VkAttachmentDescription2 a[3]={0};
    for(int i=0;i<2;i++) a[i]=(VkAttachmentDescription2){
        .sType=VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2,.format=src[i].format,.samples=src[i].samples,
        .loadOp=src[i].loadOp,.storeOp=src[i].storeOp,.stencilLoadOp=src[i].stencilLoadOp,
        .stencilStoreOp=src[i].stencilStoreOp,.initialLayout=src[i].initialLayout,.finalLayout=src[i].finalLayout};
    VkImageLayout layout=VK_IMAGE_LAYOUT_FRAGMENT_SHADING_RATE_ATTACHMENT_OPTIMAL_KHR;
    a[2]=(VkAttachmentDescription2){.sType=VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2,.format=VK_FORMAT_R8_UINT,
        .samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_LOAD,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,
        .stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .initialLayout=layout,.finalLayout=layout};
    VkAttachmentReference2 refs[3]={{VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2,0,0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,VK_IMAGE_ASPECT_COLOR_BIT},
        {VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2,0,1,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,VK_IMAGE_ASPECT_DEPTH_BIT},
        {VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2,0,2,layout,VK_IMAGE_ASPECT_COLOR_BIT}};
    VkFragmentShadingRateAttachmentInfoKHR rate={VK_STRUCTURE_TYPE_FRAGMENT_SHADING_RATE_ATTACHMENT_INFO_KHR,0,&refs[2],{16,16}};
    VkSubpassDescription2 sub={.sType=VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_2,.pNext=&rate,.viewMask=mask,
        .pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS,.colorAttachmentCount=1,.pColorAttachments=refs,.pDepthStencilAttachment=&refs[1]};
    VkRenderPassCreateInfo2 rp={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO_2,.attachmentCount=3,.pAttachments=a,.subpassCount=1,.pSubpasses=&sub};
    return vkCreateRenderPass2(device,&rp,NULL,pass)==VK_SUCCESS;
}

static int rate_image(VkRuntime *rt, Eye *eye){
    uint32_t w=(eye->width+15)/16,h=(eye->height+15)/16;
    if(!make_image(rt,w,h,1,1,1,0,VK_FORMAT_R8_UINT,VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_FRAGMENT_SHADING_RATE_ATTACHMENT_BIT_KHR,VK_IMAGE_ASPECT_COLOR_BIT,&eye->rate))return 0;
    Buffer upload={0};
    if(!make_buffer(rt,w*h,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,&upload))return 0;
    for(uint32_t y=0;y<h;y++)for(uint32_t x=0;x<w;x++){
        float u=(x+.5f)/w-.5f,v=(y+.5f)/h-.5f,r=u*u+v*v;
        ((uint8_t*)upload.mapped)[y*w+x]=r<.026f?0:r<.126f?5:10;
    }
    VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    int ok=0;
    if(vkResetCommandBuffer(rt->cmd,0)==VK_SUCCESS && vkBeginCommandBuffer(rt->cmd,&begin)==VK_SUCCESS){
        barrier(rt->cmd,eye->rate.image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_IMAGE_ASPECT_COLOR_BIT,1,1);
        VkBufferImageCopy copy={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={w,h,1}};
        vkCmdCopyBufferToImage(rt->cmd,upload.buffer,eye->rate.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
        barrier(rt->cmd,eye->rate.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_FRAGMENT_SHADING_RATE_ATTACHMENT_OPTIMAL_KHR,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_FRAGMENT_SHADING_RATE_ATTACHMENT_READ_BIT_KHR,VK_IMAGE_ASPECT_COLOR_BIT,1,1);
        ok=vkEndCommandBuffer(rt->cmd)==VK_SUCCESS && submit_wait(rt);
    }
    drop_buffer(rt,&upload);
    return ok;
}
