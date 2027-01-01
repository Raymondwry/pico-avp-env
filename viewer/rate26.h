// Gaze-driven screen-space foveation. Only the scene passes use the rate attachment.
static int rate_pass(VkDevice device, VkAttachmentDescription *src, uint32_t mask, VkFormat output, VkRenderPass *pass) {
    VkAttachmentDescription2 a[4]={0};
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
    if(output==VK_FORMAT_UNDEFINED)return vkCreateRenderPass2(device,&rp,NULL,pass)==VK_SUCCESS;

    // Tile-local HDR input, followed by full-rate tone mapping into OpenXR.
    a[3]=a[0];
    a[3].format=output;
    a[3].initialLayout=a[3].finalLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    a[0].storeOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
    VkAttachmentReference2 input=refs[0],swap=refs[0];
    input.layout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    swap.attachment=3;
    VkSubpassDescription2 stages[2]={sub,{
        .sType=VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_2,.viewMask=mask,
        .pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS,
        .inputAttachmentCount=1,.pInputAttachments=&input,
        .colorAttachmentCount=1,.pColorAttachments=&swap}};
    VkSubpassDependency2 dep={.sType=VK_STRUCTURE_TYPE_SUBPASS_DEPENDENCY_2,
        .srcSubpass=0,.dstSubpass=1,.dependencyFlags=VK_DEPENDENCY_BY_REGION_BIT|VK_DEPENDENCY_VIEW_LOCAL_BIT,
        .srcStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
        .dstStageMask=VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,.dstAccessMask=VK_ACCESS_INPUT_ATTACHMENT_READ_BIT};
    rp.attachmentCount=4;
    rp.subpassCount=2;
    rp.pSubpasses=stages;
    rp.dependencyCount=1;
    rp.pDependencies=&dep;
    return vkCreateRenderPass2(device,&rp,NULL,pass)==VK_SUCCESS;
}

static int rate_image(VkRuntime *rt, Eye *eye){
    uint32_t w=(eye->width+15)/16,h=(eye->height+15)/16;
    if(!make_image(rt,w,h,1,1,rt->mv?2:1,rt->mv?3:0,VK_FORMAT_R8_UINT,VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_FRAGMENT_SHADING_RATE_ATTACHMENT_BIT_KHR,VK_IMAGE_ASPECT_COLOR_BIT,&eye->rate))return 0;
    eye->tier=-1;
    if(rt->mv)rt->eyes[1].tier=-1;
    return make_buffer(rt,w*h*(rt->mv?2:1)*(rt->stage_output?2:1),VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,&eye->tiles);
}

// Each staging bank is reused only after its stereo fence completes.
static int fill_rate(Eye *eye,const float *focus,uint8_t *tiles,uint32_t w,uint32_t h,int stage,int half_rate,int band){
    int fallback=focus[2]<0;
    float pressure=fallback?-1.f-focus[2]:focus[2];
    int level=(int)(pressure*4+.5f);
    int x0=(int)(focus[0]*w),y0=(int)(focus[1]*h),tier=level+5*fallback+16*band;
    if(eye->tier==tier&&x0==eye->focusX&&y0==eye->focusY)return 0;
    eye->focusX=x0;eye->focusY=y0;eye->tier=tier;
    // Never shrink the tracked 1x1 core under load. Widen it on tracking loss.
    float f=fallback?.19f-.0175f*level:.12f;
    float mid=fallback?.40f-.033f*level:.36f-.025f*level;
    // A Stage atlas undergoes a second sampling pass. Avoid 4x4 blocks in it.
    if(stage){
        f=fallback?.32f:.28f;
        mid=half_rate?f+.055f:f;
    }
    // Vulkan encodes log2(width) in bits 2-3 and log2(height) in bits 0-1.
    uint8_t transition=stage&&half_rate?4:5,outer=stage?5:10;
    for(uint32_t y=0;y<h;y++){
        float v=(y+.5f)/h-focus[1];
        uint8_t *row=tiles+y*w;
        if(v*v>=mid*mid){memset(row,outer,w);continue;}
        for(uint32_t x=0;x<w;x++){
            float u=(x+.5f)/w-focus[0],r=u*u+v*v;
            row[x]=r<f*f?0:r<mid*mid?transition:outer;
        }
    }
    // Raise shading density only. Keep all existing gaze samples and use a
    // half-rate transition towards the interior, never touching a different face.
    if(band){
        int side=(band>>2)/16, edge=band&3, offset=((int)w-side)/2;
        for(int j=0;j<side;j++)for(int i=0;i<side/6;i++){
            int k=(edge&1)?side-1-i:i;
            int x=offset+(edge<2?k:j),y=offset+(edge<2?j:k);
            uint8_t *cell=tiles+y*w+x;
            if(i<side/12)*cell=0;
            else if(half_rate && *cell==5)*cell=transition;
        }
    }
    return 1;
}

static void update_rate(VkRuntime *rt,Eye *eye,const float *focus){
    uint32_t w=eye->rate.width,h=eye->rate.height,layers=rt->mv?2:1;
    int initial=eye->tier<0;
    VkDeviceSize offset=(VkDeviceSize)rt->bank*w*h*layers;
    uint8_t *tiles=(uint8_t*)eye->tiles.mapped+offset;
    int dirty;
    if(rt->full_rate){
        if(eye->tier==10)return;
        memset(tiles,0,w*h*layers);
        eye->tier=10;
        if(rt->mv)rt->eyes[1].tier=10;
        dirty=1;
    }else{
        // A multiview upload copies both layers. The inactive bank may
        // contain a different pair even if only one eye changed.
        if(rt->mv && rt->stage_output)eye->tier=rt->eyes[1].tier=-1;
        dirty=fill_rate(eye,rt->mv?rt->left_focus:focus,tiles,w,h,rt->stage_output,rt->stage_half_rate,rt->edge_band);
        if(rt->mv)dirty|=fill_rate(&rt->eyes[1],focus,tiles+w*h,w,h,rt->stage_output,rt->stage_half_rate,rt->edge_band);
    }
    if(!dirty)return;
    VkImageLayout read=VK_IMAGE_LAYOUT_FRAGMENT_SHADING_RATE_ATTACHMENT_OPTIMAL_KHR;
    VkAccessFlags access=VK_ACCESS_FRAGMENT_SHADING_RATE_ATTACHMENT_READ_BIT_KHR;
    barrier(rt->cmd,eye->rate.image,initial?VK_IMAGE_LAYOUT_UNDEFINED:read,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,initial?0:access,VK_ACCESS_TRANSFER_WRITE_BIT,VK_IMAGE_ASPECT_COLOR_BIT,1,layers);
    VkBufferImageCopy copy={.bufferOffset=offset,.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,layers},.imageExtent={w,h,1}};
    vkCmdCopyBufferToImage(rt->cmd,eye->tiles.buffer,eye->rate.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
    barrier(rt->cmd,eye->rate.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,read,VK_ACCESS_TRANSFER_WRITE_BIT,access,VK_IMAGE_ASPECT_COLOR_BIT,1,layers);
}
