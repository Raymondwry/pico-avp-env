typedef unsigned U;
typedef struct {U type;void *next;U value[64];} Feature;
extern int vkCreateInstance(void*,void*,void**),vkEnumeratePhysicalDevices(void*,U*,void**),printf(const char*,...);
extern void vkGetPhysicalDeviceFeatures2(void*,Feature*),exit(int);
void _start(void){
 void *inst=0,*dev=0; U n=1;
 struct {U t;void*p;char*a;U v;char*e;U ev,api;} app={0,0,"probe",1,0,0,0x401000};
 struct {U t;void*p;U f;void*a;U l;void*b;U e;void*c;} ci={1,0,0,&app};
 if(vkCreateInstance(&ci,0,&inst)||vkEnumeratePhysicalDevices(inst,&n,&dev)||!dev)exit(2);
 Feature quad={1000235000},features={1000059000,&quad};
 vkGetPhysicalDeviceFeatures2(dev,&features);
 printf("shaderQuadControl=%u\n",quad.value[0]);exit(0);
}
