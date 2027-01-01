// The video mesh has a local optical axis of -Z. A plane is positioned
// relative to the same Stage origin as the cube, not the scene camera.
typedef struct {
 float axis[3][3]; // right, down, forward
 float origin[3];
 int slot;
} GazePlane;

static float dot3(const float *a,const float *b){
 return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}

// Test both physical rays against the fully opaque part of the HD plane.
// Reserve margin inside the .295 feather start for motion during submission.
static int gaze_inside_core(const GazePlane *plane,const float *view,const float *dir,float ipd){
 if(plane->slot<0)return 0;
 float forward=dot3(dir,plane->axis[2]);
 if(forward<=0)return 0;
 const float limit=.50f*12.f*1344.f/(4032-13);
 for(int e=0;e<2;e++){
  float offset[3];
  for(int a=0;a<3;a++)offset[a]=view[9+a]+(e-.5f)*ipd*view[3+a]-plane->origin[a];
  float t=(12.f-dot3(offset,plane->axis[2]))/forward;
  for(int r=0;r<2;r++)
   if(fabsf(dot3(offset,plane->axis[r])+t*dot3(dir,plane->axis[r]))>limit)return 0;
 }
 return 1;
}

static int aim_plane(JNIEnv *env,jobject obj,jmethodID place,GazePlane *plane,
                     const float *dir,const float *offset){
 float yaw=atan2f(-dir[0],-dir[2]),pitch=asinf(fmaxf(-1.f,fminf(1.f,dir[1])));
 float sy=sinf(yaw),cy=cosf(yaw),sp=sinf(pitch),cp=cosf(pitch);
 GazePlane next={.axis={{cy,0,-sy},{-sy*sp,-cp,-cy*sp},{-sy*cp,sp,-cy*cp}},
                 .slot=plane->slot==0?1:0};
 memcpy(next.origin,offset,sizeof(next.origin));
 float x=sinf(.5f*pitch),w=cosf(.5f*pitch),y=sinf(.5f*yaw),z=cosf(.5f*yaw);
 if(!(*env)->CallBooleanMethod(env,obj,place,next.slot,offset[0],offset[1],offset[2],
                               z*x,y*w,-y*x,z*w))return 0;
 *plane=next;
 return 1;
}

// Each physical eye sees an off-axis frustum. Keep both world camera
// positions, the physical carrier offset and the depth convention of the base.
static void plane_matrix(float m[16],const GazePlane *plane,const float *p,
                         const float *physical,float far){
 float delta[3];
 for(int i=0;i<3;i++)delta[i]=physical[i]-plane->origin[i];
 const float radius=12.f,half=radius*1344.f/(4032-13);
 float distance=radius-dot3(delta,plane->axis[2]),k=far/(far-.05f);
 for(int c=0;c<3;c++){
  m[4*c+3]=plane->axis[2][c];
  m[4*c+2]=k*m[4*c+3];
  for(int r=0;r<2;r++)
   m[4*c+r]=(distance*plane->axis[r][c]+dot3(delta,plane->axis[r])*m[4*c+3])/half;
 }
 for(int r=0;r<4;r++)m[12+r]=-p[0]*m[r]-p[1]*m[4+r]-p[2]*m[8+r];
 m[14]-=.05f*k;
}
