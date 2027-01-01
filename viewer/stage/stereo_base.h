// Last complete stereo pair for each peripheral projection. Never read
// history from a recycled presentation image: its age is not chronological.
enum { BASE_LIMIT=1536, HISTORY_LAYERS=2*(6-1) };
typedef struct {
 Image storage;
 int valid,key[6],frame[6];
 float stamp[6];
} StereoBase;

// The primary is always live. Its change invalidates the entire history,
// so the other five faces can use consecutive stereo pairs for this pose.
static int history_slot(int face,int primary){
 return face-(face>primary);
}

// Copy before the eye targets are repurposed for the independent gaze pass.
// A layer pair always shares a pose, animation timestamp and completion fence.
static void save_eye(VkCommandBuffer cmd,StereoBase *base,VkImage src,int layer,
                     int slot,int eye,int side,int offset){
 VkImageCopy copy={
  .srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,layer,1},
  .srcOffset={offset,offset,0},
  .dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,2*slot+eye,1},
  .extent={side,side,1}};
 vkCmdCopyImage(cmd,src,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                base->storage.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
}
