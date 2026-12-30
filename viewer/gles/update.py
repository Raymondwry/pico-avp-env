import os
from pathlib import Path
os.chdir(Path(__file__).resolve().parent.parent)
p='xr.c';s=open(p).read().replace('"XR_KHR_opengl_es_enable"','"XR_KHR_opengl_es_enable","XR_FB_passthrough"').replace(' CHECK(xrCreateInstance(&ci,&inst));',''' XrExtensionProperties props[512]={0};uint32_t ne=0;
 for(int i=0;i<512;i++)props[i].type=XR_TYPE_EXTENSION_PROPERTIES;
 if(xrEnumerateInstanceExtensionProperties(0,512,&ne,props)==0)
 for(unsigned i=0;i<ne;i++){
 char *a=props[i].extensionName;int j=0;
 while(a[j]&&a[j]==ext[2][j])j++;
 if(!a[j]&&!ext[2][j])ci.enabledExtensionCount=3;
 }
 if(xrCreateInstance(&ci,&inst)<0){ci.enabledExtensionCount=2;CHECK(xrCreateInstance(&ci,&inst));}''').replace(' int w=2048;', ''' XrViewConfigurationView sizes[2]={{XR_TYPE_VIEW_CONFIGURATION_VIEW},{XR_TYPE_VIEW_CONFIGURATION_VIEW}};
 CHECK(xrEnumerateViewConfigurationViews(inst,sys,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,2,&count,sizes));
 unsigned max=sizes[0].maxImageRectWidth<sizes[0].maxImageRectHeight?sizes[0].maxImageRectWidth:sizes[0].maxImageRectHeight;
 int w=max<3072?max:3072;
 XrCompositionLayerPassthroughFB pass={XR_TYPE_COMPOSITION_LAYER_PASSTHROUGH_FB};
 int alpha=0;
 if(ci.enabledExtensionCount==3){
 PFN_xrCreatePassthroughFB create=0;PFN_xrCreatePassthroughLayerFB make=0;
 xrGetInstanceProcAddr(inst,"xrCreatePassthroughFB",(PFN_xrVoidFunction*)&create);
 xrGetInstanceProcAddr(inst,"xrCreatePassthroughLayerFB",(PFN_xrVoidFunction*)&make);
 XrPassthroughCreateInfoFB pci={XR_TYPE_PASSTHROUGH_CREATE_INFO_FB,0,XR_PASSTHROUGH_IS_RUNNING_AT_CREATION_BIT_FB};
 XrPassthroughLayerCreateInfoFB lci={XR_TYPE_PASSTHROUGH_LAYER_CREATE_INFO_FB,0,0,XR_PASSTHROUGH_IS_RUNNING_AT_CREATION_BIT_FB,XR_PASSTHROUGH_LAYER_PURPOSE_RECONSTRUCTION_FB};
 if(create&&make&&create(sess,&pci,&lci.passthrough)==0)make(sess,&lci,&pass.layerHandle);
 }
 XrEnvironmentBlendMode modes[16];
 if(!pass.layerHandle&&xrEnumerateEnvironmentBlendModes(inst,sys,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,16,&count,modes)==0)
 for(int i=0;i<count;i++)if(modes[i]==XR_ENVIRONMENT_BLEND_MODE_ALPHA_BLEND)alpha=1;
 (*e)->SetBooleanField(e,obj,(*e)->GetFieldID(e,cls,"mixed","Z"),pass.layerHandle||alpha);
 __android_log_print(4,"Horizon","size %d recommended %d max %d extension %d pass %d alpha %d",w,sizes[0].recommendedImageRectWidth,max,ci.enabledExtensionCount,!!pass.layerHandle,alpha);''').replace('const XrCompositionLayerBaseHeader *layers[]={(void*)&layer};','''if(pass.layerHandle||alpha)layer.layerFlags=XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT|XR_COMPOSITION_LAYER_UNPREMULTIPLIED_ALPHA_BIT;
 const XrCompositionLayerBaseHeader *layers[]={(void*)&pass,(void*)&layer};''').replace('XR_ENVIRONMENT_BLEND_MODE_OPAQUE,0,layers','alpha?XR_ENVIRONMENT_BLEND_MODE_ALPHA_BLEND:XR_ENVIRONMENT_BLEND_MODE_OPAQUE,0,layers+(!pass.layerHandle)').replace('fe.layerCount=1','fe.layerCount=pass.layerHandle?2:1')
open(p,'w').write(s)
p='ViewXR.java';s=open(p).read().replace(' volatile boolean stop;', ''' volatile boolean mixed,stop;volatile float target=1;float immersion=1;
 public boolean dispatchGenericMotionEvent(android.view.MotionEvent event){
 if(event.getActionMasked()==android.view.MotionEvent.ACTION_SCROLL){
 float delta=event.getAxisValue(android.view.MotionEvent.AXIS_SCROLL);
 if(delta==0)delta=event.getAxisValue(android.view.MotionEvent.AXIS_VSCROLL);
 if(delta!=0&&mixed){target=Math.max(0,Math.min(1,target+Math.signum(delta)*.04f));android.util.Log.i("Horizon","dial "+target);return true;}}
 return super.dispatchGenericMotionEvent(event);}
''').replace('uniform float time;','uniform float time,opacity;').replace('color=vec4(c,1.)','color=vec4(c,opacity)').replace('if(desert!=null)desert.sky();','''immersion+=(target-immersion)*.12f;
 if(desert!=null)desert.sky(w);
 glUniform1f(glGetUniformLocation(prog,"opacity"),immersion);''')
open(p,'w').write(s)
p='Desert.java';s=open(p).read().replace('glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,2048,2048);','').replace('void sky(){','int resolution;void sky(int w){if(resolution!=w){resolution=w;glBindRenderbuffer(GL_RENDERBUFFER,depth);glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,w,w);}').replace('uniform sampler2D tex;', 'uniform highp sampler2D tex;uniform float opacity;').replace('texture(tex,uv)','texture(tex,uv,-.45)').replace('vec3(.4545)),1.','vec3(.4545)),opacity').replace(' glUniform4f(glGetUniformLocation(program,"q")',' glUniform1f(glGetUniformLocation(program,"opacity"),app.immersion);glUniform4f(glGetUniformLocation(program,"q")').replace('int pos=88','if(glGetString(GL_EXTENSIONS).contains("GL_EXT_texture_filter_anisotropic"))glTexParameterf(target,0x84FE,8f);int pos=88')
open(p,'w').write(s)
