// Last complete stereo pair for each peripheral projection. Never read
// history from a recycled presentation image: its age is not chronological.
enum { BASE_LIMIT=1536 };
typedef struct {
 Image storage;
 int valid,key[6],frame[6];
 float stamp[6];
} StereoBase;

static void base_layout(VkCommandBuffer cmd,StereoBase *base,int writing){
 VkImageLayout src=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,dst=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
 barrier(cmd,base->storage.image,writing?src:dst,writing?dst:src,
         writing?VK_ACCESS_TRANSFER_READ_BIT:VK_ACCESS_TRANSFER_WRITE_BIT,
         writing?VK_ACCESS_TRANSFER_WRITE_BIT:VK_ACCESS_TRANSFER_READ_BIT,
         VK_IMAGE_ASPECT_COLOR_BIT,1,12);
}

// Copy before the eye targets are repurposed for the independent gaze pass.
// A layer pair always shares a pose, animation timestamp and completion fence.
static void save_eye(VkCommandBuffer cmd,StereoBase *base,VkImage src,int layer,
                     int face,int eye,int side,int offset){
 if(!eye)base_layout(cmd,base,1);
 VkImageCopy copy={
  .srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,layer,1},
  .srcOffset={offset,offset,0},
  .dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,2*face+eye,1},
  .extent={side,side,1}};
 vkCmdCopyImage(cmd,src,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                base->storage.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
 if(eye)base_layout(cmd,base,0);
}
