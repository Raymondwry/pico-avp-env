#version 450
precision highp float;
precision highp int;
layout(location=0) in vec2 uv;
layout(location=0) out vec4 color;
layout(binding=0) uniform sampler2D src;
layout(push_constant) uniform Region { int side; int offset; int tile; int left; int upper; };

mediump float luma(mediump vec3 c){return dot(c,vec3(.25,.625,.125));}
void main(){
    vec2 p=floor(uv*float(side))+.5;
    // Each output is centered between four independently shaded samples.
    vec2 pos=(p*2.+float(offset))/vec2(textureSize(src,0));
    mediump vec3 c=textureLod(src,pos,0.).rgb;
    vec2 a=vec2(left,upper),b=vec2(tile-side)-a;
    vec2 dist=min(p+step(a,vec2(0.))*side,vec2(side)-p+step(b,vec2(0.))*side);
    color=vec4(c,smoothstep(0.,.16*side,min(dist.x,dist.y)));
    if(any(lessThan(p,vec2(1.)))||any(greaterThan(p,vec2(side-1))))return;
    mediump vec3 n=textureLodOffset(src,pos,0.,ivec2(0,-2)).rgb;
    mediump vec3 s=textureLodOffset(src,pos,0.,ivec2(0,2)).rgb;
    mediump vec3 w=textureLodOffset(src,pos,0.,ivec2(-2,0)).rgb;
    mediump vec3 e=textureLodOffset(src,pos,0.,ivec2(2,0)).rgb;
    mediump vec3 lo=min(c,min(min(n,s),min(w,e)));
    mediump vec3 hi=max(c,max(max(n,s),max(w,e)));
    mediump float span=luma(hi-lo);
    // Restore local contrast on textures, not on hard silhouettes.
    mediump vec3 detail=c-.25*(n+s+w+e);
    mediump vec3 sharp=clamp(c+clamp(.46*detail,vec3(-.025),vec3(.025)),lo,hi);
    color.rgb=mix(sharp,c,smoothstep(.065,.18,span));
}
