// Last complete stereo pair for each peripheral projection. Never read
// history from a recycled presentation image: its age is not chronological.
// Primary, high-facing and late-repair projections never enter history.
enum { BASE_LIMIT=1280, HISTORY_LAYERS=2*(6-1) };
typedef struct {
 Image storage;
 int valid,key[6],frame[6];
 uint64_t coverage[6];
 float stamp[6];
} StereoBase;

// Promote immediately, release only after crossing the lower boundary.
// A small tracking wobble must not keep changing the grid or the VRS map.
static int base_side(int previous,float facing,int dominant){
 if(dominant || facing>.65f || (previous>=1536 && facing>.62f))return 1536;
 if(facing>.30f || (previous>=BASE_LIMIT && facing>.27f))return BASE_LIMIT;
 if(facing>-.35f || (previous>=832 && facing>-.38f))return 832;
 return 512;
}

// Off-axis faces that may enter history use a fixed sampling pattern even
// on live frames. Cache eligibility alone must never change their pixels.
static int fixed_base_rate(int previous,float gaze,float facing,int side){
 return side<=BASE_LIMIT && ((gaze>.10f && gaze<.36f && facing<.55f) ||
        (previous && gaze>.07f && gaze<.39f && facing<.58f));
}

// The primary is always live. Its change invalidates the entire history,
// so the other five faces can use consecutive stereo pairs for this pose.
static int history_slot(int face,int primary){
 return face-(face>primary);
}

// Copy before the eye targets are repurposed for the independent gaze pass.
// A layer pair always shares a pose, animation timestamp and completion fence.
static void save_eye(VkCommandBuffer cmd,StereoBase *base,VkImage src,int layer,
                     int slot,int eye,int side,int offset,VkRect2D clip){
 if(!clip.extent.width)clip=(VkRect2D){{offset,offset},{side,side}};
 VkImageCopy copy={
  .srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,layer,1},
  .srcOffset={clip.offset.x,clip.offset.y,0},
  .dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,2*slot+eye,1},
  .dstOffset={clip.offset.x-offset,clip.offset.y-offset,0},
  .extent={clip.extent.width,clip.extent.height,1}};
 vkCmdCopyImage(cmd,src,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                base->storage.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
}
