from pathlib import Path
s=Path('xr.c').read_text().replace('    int samples=0;', '    static int probe=0; int samples=0;')
s=s.replace('    if (!vk_runtime_create','    for(int j=0;j<2;j++){width[j]=1536;height[j]=1424;}\n    if (!vk_runtime_create')
s=s.replace('                float time_of_day =','''                if(capture){
                    time=(probe/2)*.05f;
                    for(int j=0;j<2;j++)v[j].pose=(XrPosef){{0,0,0,1},{0,0,0}};
                }
                float time_of_day =''')
s=s.replace('if(valid)gaze_uv(world_to_proj,dir,uv);','if(capture){uv[2]=0;uv[3]=probe%2;}else if(valid)gaze_uv(world_to_proj,dir,uv);').replace('float uv[3]', 'float uv[4]').replace('if (!submitted && capture) vk_runtime_capture(runtime,e,obj);','if (capture&&probe<168){vk_runtime_capture(runtime,e,obj);probe++;}')
Path('rain30/probe.c').write_text(s)
s=Path('vk_rt.c').read_text().replace('        fill_push(rt, draw, variant, push,eye);','        if(focus[3]==0&&!strncmp(variant->name,"ark_rain",8))continue;\n        fill_push(rt, draw, variant, push,eye);')
assert 'focus[3]' in s
a=s.index('    jmethodID save =');b=s.index('done:',a)
s=s[:a]+'''    static uint8_t *dry;
    static int sequence;
    if(!dry)dry=malloc(bytes);
    uint8_t *pixels=readback.mapped;
    if(!(sequence%2))memcpy(dry,pixels,bytes);
    else {
        int count=0; long sum=0;
        for(int j=0;j<bytes;j+=4){
            int delta=abs((int)dry[j]-pixels[j])+abs((int)dry[j+1]-pixels[j+1])+abs((int)dry[j+2]-pixels[j+2]);
            if(delta>6){count++;sum+=delta;}
        }
        LOG("rainTest %d %d %ld",sequence/2,count,sum);
    }
    sequence++; if(sequence==168){free(dry);dry=NULL;sequence=0;}
'''+s[b:]
Path('rain30/draw.c').write_text(s)
