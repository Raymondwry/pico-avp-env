// Resolve a rendered eye directly into the Stage atlas, without a third image.
typedef struct {
 VkPipeline pipeline;
 VkPipelineLayout layout;
 VkRenderPass pass;
 VkDescriptorPool pool;
 VkDescriptorSet set[2];
 VkImageView views[16];
 VkFramebuffer fb[16];
} Resolve;

static int create_resolve(Resolve *r,VkRuntime *rt,AAssetManager *assets,Image eye[2],
                          VkExtent2D size,VkImage *images,uint32_t count){
 VkDevice d=rt->device;
 VkAttachmentDescription attachment={.format=rt->swap_format,.samples=VK_SAMPLE_COUNT_1_BIT,
  .loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,
  .stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,
  .initialLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,.finalLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
 VkAttachmentReference ref={0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
 VkSubpassDescription sub={.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS,.colorAttachmentCount=1,.pColorAttachments=&ref};
 VkRenderPassCreateInfo pass={VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,0,0,1,&attachment,1,&sub};
 if(vkCreateRenderPass(d,&pass,0,&r->pass)!=VK_SUCCESS)return 0;
 for(uint32_t i=0;i<count;i++){
  VkImageViewCreateInfo view={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.image=images[i],
   .viewType=VK_IMAGE_VIEW_TYPE_2D,.format=rt->swap_format,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
  if(vkCreateImageView(d,&view,0,&r->views[i])!=VK_SUCCESS)return 0;
  VkFramebufferCreateInfo fb={VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,0,0,r->pass,1,&r->views[i],size.width,size.height,1};
  if(vkCreateFramebuffer(d,&fb,0,&r->fb[i])!=VK_SUCCESS)return 0;
 }
 VkDescriptorPoolSize entries={VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,2};
 VkDescriptorPoolCreateInfo pool={VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,0,0,2,1,&entries};
 if(vkCreateDescriptorPool(d,&pool,0,&r->pool)!=VK_SUCCESS)return 0;
 VkDescriptorSetLayout layouts[]={rt->post_set_layout,rt->post_set_layout};
 VkDescriptorSetAllocateInfo alloc={VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,0,r->pool,2,layouts};
 if(vkAllocateDescriptorSets(d,&alloc,r->set)!=VK_SUCCESS)return 0;
 for(int e=0;e<2;e++){
  VkDescriptorImageInfo image={rt->post_sampler,eye[e].view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
  VkWriteDescriptorSet write={VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,0,r->set[e],0,0,1,entries.type,&image};
  vkUpdateDescriptorSets(d,1,&write,0,0);
 }
 VkPushConstantRange push={VK_SHADER_STAGE_FRAGMENT_BIT,0,16};
 VkPipelineLayoutCreateInfo layout={VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,0,0,1,layouts,1,&push};
 if(vkCreatePipelineLayout(d,&layout,0,&r->layout)!=VK_SUCCESS)return 0;
 VkShaderModule frag=load_module(rt,assets,"resolve.spv");
 if(!frag)return 0;
 VkPipelineShaderStageCreateInfo stages[]={
  {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,0,0,VK_SHADER_STAGE_VERTEX_BIT,rt->post_vert,"main"},
  {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,0,0,VK_SHADER_STAGE_FRAGMENT_BIT,frag,"main"}};
 VkPipelineVertexInputStateCreateInfo vi={VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
 VkPipelineInputAssemblyStateCreateInfo ia={VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,0,0,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
 VkPipelineViewportStateCreateInfo vp={.sType=VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,.viewportCount=1,.scissorCount=1};
 VkPipelineRasterizationStateCreateInfo rs={.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,.lineWidth=1};
 VkPipelineMultisampleStateCreateInfo ms={.sType=VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT};
 // Write straight RGBA; the transparent Stage material applies opacity.
 VkPipelineColorBlendAttachmentState blend={.colorWriteMask=15,.blendEnable=VK_FALSE};
 VkPipelineColorBlendStateCreateInfo cb={.sType=VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,.attachmentCount=1,.pAttachments=&blend};
 VkDynamicState states[]={VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};
 VkPipelineDynamicStateCreateInfo dyn={VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,0,0,2,states};
 VkGraphicsPipelineCreateInfo info={.sType=VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,.stageCount=2,.pStages=stages,
  .pVertexInputState=&vi,.pInputAssemblyState=&ia,.pViewportState=&vp,.pRasterizationState=&rs,
  .pMultisampleState=&ms,.pColorBlendState=&cb,.pDynamicState=&dyn,.layout=r->layout,.renderPass=r->pass};
 VkResult result=vkCreateGraphicsPipelines(d,0,1,&info,0,&r->pipeline);
 vkDestroyShaderModule(d,frag,0);
 return result==VK_SUCCESS;
}

// Piecewise-linear mapping shared by the mesh, blits and gaze pass.
// Tile dimensions are multiples of 16; crop boundaries are multiples of 4.
static int atlas_pixel(int p,int tile){
 if(p<tile/4)return 3*p/4;
 if(p>3*tile/4)return tile-3*(tile-p)/4;
 return (10*p-tile)/8;
}

// A quarter maps to either 324 or 540 atlas texels, both divisible by 9.
// Split it 4:5 only if both source offsets are integral as well.
static int cell_grid(int side){return (side-4)%36==0?8:4;}
static int cell_pos(int i,int grid){return grid==8?9*(i/2)+4*(i%2):9*i;}

static void project_base(VkCommandBuffer cmd,VkImage src,int layer,VkImage atlas,
                         int x,int y,int tile,int offset,int side,uint64_t mask){
 VkImageBlit regions[64];
 unsigned count=0;
 int border=side<tile?2:0;
 int span=side-2*border;
 // Merge adjacent cells unless coverage or projection slope changes.
 int grid=cell_grid(side),ys[9]={0},ny=0;
 for(int i=1;i<grid;i++){
  int knot=i==grid/4 || i==3*grid/4;
  if(knot || ((mask^(mask>>grid))&(((UINT64_C(1)<<grid)-1)<<(grid*(i-1)))))ys[++ny]=i;
 }
 ys[++ny]=grid;
 // A cut in one row must not split unrelated runs in another row.
 for(int j=0;j<ny;j++)for(int i=0;i<grid;){
  unsigned row=(unsigned)(mask>>(grid*ys[j]));
  int start=i++;
  if(!(row&(1u<<start)))continue;
  while(i<grid && i!=grid/4 && i!=3*grid/4 && (row&(1u<<i)))i++;
  VkImageBlit *r=&regions[count++];
  *r=(VkImageBlit){.srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,layer,1},
                   .dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1}};
  for(int k=0;k<2;k++){
   int u=cell_pos(k?i:start,grid),v=cell_pos(ys[j+k],grid);
   r->srcOffsets[k]=(VkOffset3D){offset+border+u*span/36,offset+border+v*span/36,k};
   r->dstOffsets[k]=(VkOffset3D){x+atlas_pixel(u*tile/36,tile),y+atlas_pixel(v*tile/36,tile),k};
  }
 }
 vkCmdBlitImage(cmd,src,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,atlas,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,count,regions,VK_FILTER_LINEAR);
}

// Both eyes are complete before either is consumed. Transition them together
// with their destination, including only the affected history layers.
static VkImageMemoryBarrier pair_change(VkImage image,int layer,int count,int restore,
                                       VkImageLayout from,VkImageLayout to,VkAccessFlags before,VkAccessFlags after){
 return (VkImageMemoryBarrier){.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
    .srcAccessMask=restore?after:before,.dstAccessMask=restore?before:after,
    .oldLayout=restore?to:from,.newLayout=restore?from:to,
    .srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
    .image=image,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,layer,count}};
}

static void pair_layout(VkCommandBuffer cmd,Image eye[2],VkImage dst,int slot,int restore){
 int layered=eye[0].image==eye[1].image;
 int detail=slot<0,count=0;
 VkImageMemoryBarrier changes[3];
 for(int e=0;e<2-layered;e++)
  changes[count++]=pair_change(eye[e].image,0,1+layered,restore,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
      detail?VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
      VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,detail?VK_ACCESS_SHADER_READ_BIT:VK_ACCESS_TRANSFER_READ_BIT);
 if(detail)
  changes[count++]=pair_change(dst,0,1,restore,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
      VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
 else if(dst)
  changes[count++]=pair_change(dst,2*slot,2,restore,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
      VK_ACCESS_TRANSFER_READ_BIT,VK_ACCESS_TRANSFER_WRITE_BIT);
 vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                      0,0,NULL,0,NULL,count,changes);
}

static void resolve_pair(Resolve *r,VkCommandBuffer cmd,VkImage atlas,int idx,Image eye[2],
                         int tile,int slot,int clearBoth,const float *motion){
 // Only the transparent column is redrawn. When a recycled image switches
 // slots, clear its old slot as part of the same stereo submission.
 pair_layout(cmd,eye,atlas,-1,0);
 int x=3*tile,width=1680;
 VkClearValue zero={0};
 for(int e=0;e<2;e++){
  int top=e*2*tile;
  int y=top+slot*tile;
  VkRect2D rect={{x,clearBoth?top:y},{tile,clearBoth?2*tile:tile}};
  VkViewport viewport={x+24,y+24,width,width,0,1};
  // Pixel centers 0.5..7.5 lie outside the .495 feather (8.4 px).
  // The render pass still clears the entire slot, including the old plane.
  int guard=width/200;
  VkRect2D visible={{x+24+guard,y+24+guard},{width-2*guard,width-2*guard}};
  VkRenderPassBeginInfo pass={VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,0,r->pass,r->fb[idx],rect,1,&zero};
  vkCmdBeginRenderPass(cmd,&pass,VK_SUBPASS_CONTENTS_INLINE);
  vkCmdSetViewport(cmd,0,1,&viewport);
  vkCmdSetScissor(cmd,0,1,&visible);
  vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,r->pipeline);
  vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,r->layout,0,1,&r->set[e],0,0);
  struct {int width;float x,y,stretch;} region={width,motion[0],motion[1],motion[2]};
  vkCmdPushConstants(cmd,r->layout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(region),&region);
  vkCmdDraw(cmd,3,1,0,0);
  vkCmdEndRenderPass(cmd);
 }
 pair_layout(cmd,eye,atlas,-1,1);
}

static void destroy_resolve(Resolve *r,VkDevice d){
 vkDestroyPipeline(d,r->pipeline,0);
 vkDestroyPipelineLayout(d,r->layout,0);
 vkDestroyDescriptorPool(d,r->pool,0);
 for(int i=0;i<16;i++){
  vkDestroyFramebuffer(d,r->fb[i],0);
  vkDestroyImageView(d,r->views[i],0);
 }
 vkDestroyRenderPass(d,r->pass,0);
}
