from pathlib import Path
p=Path('xr.c')
s=Path('vk28/xr.c').read_text().replace('JNIEXPORT jint JNICALL Java_local_pico_horizon_ViewXR_render','#include "gaze.h"\nJNIEXPORT jint JNICALL Java_local_pico_horizon_ViewXR_render').replace('    XrInstance inst = 0;', '    Gaze gaze={0}; int tracked=0;\n    XrInstance inst = 0;')
s=s.replace('char *a = props[i].extensionName;', '''char *a = props[i].extensionName;
            if(!tracked&&streq(a,XR_EXT_EYE_GAZE_INTERACTION_EXTENSION_NAME)){tracked=1;ext[extCount++]=a;}''').replace('hasLayerSettings = hasColorSpace = hasPerf = 0;', 'tracked=hasLayerSettings = hasColorSpace = hasPerf = 0;')
s=s.replace('    const float eye_height', '''    tracked=rates&&tracked&&gaze_setup(&gaze,inst,sys,sess);
    __android_log_print(4,"Horizon","eye gaze binding=%d",tracked);
    const float eye_height''')
s=s.replace('                struct timespec before, after;', '''                float dir[3];
                int valid=tracked&&gaze_frame(&gaze,sess,space,frame.predictedDisplayTime,dir);
                if(valid!=gaze.valid){gaze.valid=valid;__android_log_print(4,"Horizon","eye gaze active=%d",valid);}
                struct timespec before, after;''')
s=s.replace('                    VkExtent2D extent', '''                    float uv[2]={.5f,.5f};
                    if(valid)gaze_uv(world_to_proj,dir,uv);
                    VkExtent2D extent''').replace('time_of_day, immersion, gamma);','time_of_day, immersion, gamma,uv);')
s=s.replace('    if (sess) xrDestroySession(sess);','    if(gaze.space)xrDestroySpace(gaze.space);\n    if (sess) xrDestroySession(sess);\n    if(gaze.set)xrDestroyActionSet(gaze.set);')
a=s.index('                        // Ignore short spikes')
b=s.index('                        samples = 0;',a)
s=s[:a]+'''                        // Preserve native resolution. Adapt the peripheral shading budget only.
                        if(load>1.04f)pressure=fminf(1.f,pressure+.25f);
                        else if(load<.80f)pressure=fmaxf(0.f,pressure-.10f);
'''+s[b:]
s=s.replace('int samples = 0, overload = 0, spare = 0;', 'int samples=0; float pressure=0;').replace('float uv[2]={.5f,.5f};','float uv[3]={.5f,.5f,pressure};')
p.write_text(s)
for n in ['vk_rt.c','vk_rt.h']:
 s=Path('vk28',n).read_text().replace('float alpha, float gamma)', 'float alpha, float gamma,const float *focus)')
 s=s.replace('Image color, depth, rate;', 'Image color, depth, rate; Buffer tiles; int focusX,focusY,tier;').replace('drop_image(rt,&eye->rate);','drop_image(rt,&eye->rate); drop_buffer(rt,&eye->tiles);')
 s=s.replace('    VkClearValue clears[2];','    if(rt->rates)update_rate(rt,dst,focus);\n    VkClearValue clears[2];')
 Path(n).write_text(s)
