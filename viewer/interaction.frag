#version 450
layout(binding=0) uniform sampler2D atlas;
layout(location=0) in vec2 uv;
layout(location=1) flat in float gazed;
layout(location=0) out vec4 color;
void main(){
    color=texture(atlas,uv);
    if(color.a<.5)discard;
    float fill=smoothstep(.18,.72,color.r);
    color.rgb=mix(color.rgb,vec3(.58),gazed*fill);
}
