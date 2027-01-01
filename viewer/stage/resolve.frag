#version 450
precision highp float;
precision highp int;
layout(location=0) in vec2 uv;
layout(location=0) out vec4 color;
layout(binding=0) uniform sampler2D src;
layout(push_constant) uniform Region { int width; float axisX; float axisY; float stretch; };

mediump float luma(mediump vec3 c){return dot(c,vec3(.25,.625,.125));}
void main(){
    // One rectilinear full-rate pass at the old front-center sampling
    // density, independent of the number and orientation of base faces.
    float side=float(textureSize(src,0).x)*.5;
    vec2 p=(floor(uv*float(width))+.5)*side/float(width);
    // Fade each edge independently, with a transparent guard even during
    // motion. Preserve the full-density core along the tracking direction.
    vec2 edge=abs(p/side-.5);
    // resolve_pair scissors the transparent guard; the slot clears to zero.
    vec2 core=.295/(1.-abs(vec2(axisX,axisY))*stretch);
    vec2 weight=1.-smoothstep(core,vec2(.495),edge);
    float opacity=weight.x*weight.y;
    vec2 texel=1./vec2(textureSize(src,0));
    vec2 pos=p*2.*texel;
    // The .495 guard above leaves >13 source texels at 2688 px.
    vec2 tap=.4*texel;
    mediump vec3 c=.25*(textureLod(src,pos+tap,0.).rgb+textureLod(src,pos-tap,0.).rgb
               +textureLod(src,pos+vec2(tap.x,-tap.y),0.).rgb
               +textureLod(src,pos+vec2(-tap.x,tap.y),0.).rgb);
    color=vec4(c,opacity);
    mediump vec3 n=textureLodOffset(src,pos,0.,ivec2(0,-2)).rgb;
    mediump vec3 s=textureLodOffset(src,pos,0.,ivec2(0,2)).rgb;
    mediump vec3 w=textureLodOffset(src,pos,0.,ivec2(-2,0)).rgb;
    mediump vec3 e=textureLodOffset(src,pos,0.,ivec2(2,0)).rgb;
    mediump vec3 lo=min(c,min(min(n,s),min(w,e)));
    mediump vec3 hi=max(c,max(max(n,s),max(w,e)));
    mediump float span=luma(hi-lo);
    // Recover low-contrast texture detail without amplifying near-flat
    // quantization noise or sharpening hard silhouettes. No extra taps.
    if(span<.18){
        mediump vec3 detail=c-.25*(n+s+w+e);
        mediump float gain=.46+.22*smoothstep(.012,.04,span)*(1.-smoothstep(.065,.12,span));
        mediump vec3 sharp=clamp(c+clamp(gain*detail,vec3(-.025),vec3(.025)),lo,hi);
        color.rgb=mix(sharp,c,smoothstep(.065,.18,span));
    }
    // Coverage reconstruction along oblique silhouettes. Do not filter
    // across the edge or touch a local extremum (isolated leaf / fine line).
    if(span>.08){
        vec2 gradient=vec2(luma(e-w),luma(s-n));
        float length2=dot(gradient,gradient);
        float center=luma(c);
        vec4 levels=vec4(luma(e),luma(w),luma(n),luma(s));
        vec2 low=min(levels.xy,levels.zw),high=max(levels.xy,levels.zw);
        float margin=min(center-min(low.x,low.y),max(high.x,high.y)-center);
        if(length2>.01 && margin>.01){
            vec2 along=vec2(-gradient.y,gradient.x)*inversesqrt(length2)*texel;
            mediump vec3 side=.5*(textureLod(src,pos+along,0.).rgb+textureLod(src,pos-along,0.).rgb);
            float diagonal=abs(gradient.x*gradient.y)/length2;
            color.rgb=mix(color.rgb,clamp(side,lo,hi),.42*diagonal*smoothstep(.08,.22,span));
        }
    }
}
