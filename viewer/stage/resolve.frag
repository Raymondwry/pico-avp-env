#version 450
precision highp float;
precision highp int;
layout(location=0) in vec2 uv;
layout(location=0) out vec4 color;
layout(binding=0) uniform sampler2D src;
layout(push_constant) uniform Region { int side; int offset; int tile; int left; int upper; int width; int height; };

mediump float luma(mediump vec3 c){return dot(c,vec3(.25,.625,.125));}
void main(){
    // Invert the mesh UV mapping in projected pixels. Keep the feather
    // and stereo crop in the original projection, including across knots.
    vec2 a=vec2(left,upper),b=vec2(tile-side)-a;
    float t=float(tile);
    vec2 start=.75*a+.5*clamp(a-.25*t,0.,.5*t);
    vec2 q=start+floor(uv*vec2(width,height))+.5;
    vec2 p=(q-clamp(q-.1875*t,0.,.625*t)*.4)/.75-a;
    vec2 texel=1./vec2(textureSize(src,0));
    vec2 pos=(p*2.+float(offset))*texel;
    // Match the 2x2 reconstruction footprint to the local projection slope.
    vec2 slope=step(abs(q-.5*t),vec2(.3125*t));
    vec2 tap=mix(vec2(2./3.),vec2(.4),slope)*texel;
    tap=min(tap,max(vec2(0.),2.*min(p,vec2(side)-p)-.5)*texel);
    mediump vec3 c=.25*(textureLod(src,pos+tap,0.).rgb+textureLod(src,pos-tap,0.).rgb
               +textureLod(src,pos+vec2(tap.x,-tap.y),0.).rgb
               +textureLod(src,pos+vec2(-tap.x,tap.y),0.).rgb);
    vec2 dist=min(p+step(a,vec2(0.))*side,vec2(side)-p+step(b,vec2(0.))*side);
    // Smooth the corner of the feather without fading shared cube edges.
    float radius=.24*float(side);
    vec2 corner=max(vec2(radius)-dist,vec2(0.));
    float edge=min(min(dist.x,dist.y),radius-length(corner));
    // Keep the gradual seam, but blend less of the upscaled base into
    // the mid-field. The SSAA footprint and crop size stay unchanged.
    color=vec4(c,smoothstep(0.,.15*float(side),edge));
    if(any(lessThan(p,vec2(1.25)))||any(greaterThan(p,vec2(float(side)-1.25))))return;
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
