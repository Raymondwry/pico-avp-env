typedef struct { XrActionSet set; XrAction pose; XrSpace space; int valid; } Gaze;
static int gaze_setup(Gaze *g,XrInstance inst,XrSystemId sys,XrSession sess){
    XrSystemEyeGazeInteractionPropertiesEXT eye={XR_TYPE_SYSTEM_EYE_GAZE_INTERACTION_PROPERTIES_EXT};
    XrSystemProperties props={XR_TYPE_SYSTEM_PROPERTIES,&eye};
    if(xrGetSystemProperties(inst,sys,&props)<0||!eye.supportsEyeGazeInteraction)return 0;
    XrActionSetCreateInfo set={XR_TYPE_ACTION_SET_CREATE_INFO,NULL,"attention","Gaze",0};
    XrActionCreateInfo action={XR_TYPE_ACTION_CREATE_INFO,NULL,"look",XR_ACTION_TYPE_POSE_INPUT,0,NULL,"View direction"};
    XrPath profile,path;
    if(xrCreateActionSet(inst,&set,&g->set)<0||xrCreateAction(g->set,&action,&g->pose)<0||
       xrStringToPath(inst,"/interaction_profiles/ext/eye_gaze_interaction",&profile)<0||
       xrStringToPath(inst,"/user/eyes_ext/input/gaze_ext/pose",&path)<0)return 0;
    XrActionSuggestedBinding binding={g->pose,path};
    XrInteractionProfileSuggestedBinding suggested={XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING,NULL,profile,1,&binding};
    XrSessionActionSetsAttachInfo attach={XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO,NULL,1,&g->set};
    XrActionSpaceCreateInfo space={XR_TYPE_ACTION_SPACE_CREATE_INFO,NULL,g->pose,XR_NULL_PATH,{{0,0,0,1},{0,0,0}}};
    return xrSuggestInteractionProfileBindings(inst,&suggested)>=0&&xrAttachSessionActionSets(sess,&attach)>=0&&xrCreateActionSpace(sess,&space,&g->space)>=0;
}
static int gaze_frame(Gaze *g,XrSession s,XrSpace ref,XrTime when,float *dir){
    XrActiveActionSet active={g->set,XR_NULL_PATH};
    XrActionsSyncInfo sync={XR_TYPE_ACTIONS_SYNC_INFO,NULL,1,&active};
    XrActionStateGetInfo get={XR_TYPE_ACTION_STATE_GET_INFO,NULL,g->pose,XR_NULL_PATH};
    XrActionStatePose state={XR_TYPE_ACTION_STATE_POSE};
    XrSpaceLocation loc={XR_TYPE_SPACE_LOCATION};
    if(xrSyncActions(s,&sync)!=XR_SUCCESS||xrGetActionStatePose(s,&get,&state)<0||!state.isActive||
       xrLocateSpace(g->space,ref,when,&loc)<0||!(loc.locationFlags&XR_SPACE_LOCATION_ORIENTATION_VALID_BIT))return 0;
    XrQuaternionf q=loc.pose.orientation;
    dir[0]=-2*(q.x*q.z+q.w*q.y);dir[1]=-2*(q.y*q.z-q.w*q.x);dir[2]=2*(q.x*q.x+q.y*q.y)-1;
    return 1;
}
static void gaze_uv(const float *m,const float *dir,float *uv){
    float w=m[3]*dir[0]+m[7]*dir[1]+m[11]*dir[2];
    if(!(w>.1f))return;
    for(int i=0;i<2;i++){
        float a=(m[i]*dir[0]+m[4+i]*dir[1]+m[8+i]*dir[2])/w;
        uv[i]=fmaxf(0.f,fminf(1.f,.5f+.5f*a));
    }
}
