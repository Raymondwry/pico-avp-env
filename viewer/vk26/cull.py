from pathlib import Path
s=Path('vk26/batch.c').read_text().replace('float center[3];','float center[3], low[3], high[3];\n    int bounded;',1)
s=s.replace('draw->center[axis] += value;', '''draw->center[axis] += value;
            if(!v||value<draw->low[axis])draw->low[axis]=value;
            if(!v||value>draw->high[axis])draw->high[axis]=value;''')
i=s.index('    if (vertices) for (int axis')
s=s[:i]+'''    // Restrict rejection to static world-space geometry. Animated cards,
    // billboards, displaced water and skydomes can exceed their source bounds.
    static const float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    draw->bounded=vertices && !memcmp(draw->transform,identity,64) &&
        (!strncmp(variant->name,"ark_base",8)||!strncmp(variant->name,"ark_treeAnimated",16));
'''+s[i:]
i=s.index('int vk_runtime_draw(')
s=s[:i]+'''// Reject only when all eight corners lie outside the same side plane.
static int outside(const Draw *d,const float *m){
    if(!d->bounded)return 0;
    for(int axis=0;axis<2;axis++)for(int sign=-1;sign<=1;sign+=2){
        float farthest=m[15]+sign*m[12+axis];
        for(int j=0;j<3;j++){
            float k=m[4*j+3]+sign*m[4*j+axis];
            farthest+=k*(k>0?d->high[j]+2.f:d->low[j]-2.f);
        }
        if(farthest<0)return 1;
    }
    return 0;
}

'''+s[i:]
s=s.replace('if (!d->ready || (variant->state & 1))','if (!d->ready || (variant->state & 1) || outside(d,world_to_proj))').replace('if (!d->ready || !(rt->variants[d->variant].state & 1))','if (!d->ready || !(rt->variants[d->variant].state & 1) || outside(d,world_to_proj))')
Path('vk_rt.c').write_text(s)
