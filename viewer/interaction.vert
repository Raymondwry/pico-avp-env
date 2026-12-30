#version 450
layout(push_constant) uniform Shape { mat4 vp; vec4 position[2]; vec4 right; vec4 up; } s;
layout(location=0) out vec2 uv;
const ivec2 corner[6]=ivec2[](ivec2(0,0),ivec2(1,0),ivec2(0,1),ivec2(1,0),ivec2(1,1),ivec2(0,1));
void main(){
    vec2 k=vec2(corner[gl_VertexIndex%6]);
    vec4 center=s.position[gl_InstanceIndex];
    uv=vec2((center.w+k.x)*.5,k.y);
    float scale=s.right.w==float(gl_InstanceIndex+1)?1.12:1.;
    vec3 p=center.xyz+scale*((k.x-.5)*s.right.xyz+(.5-k.y)*s.up.xyz);
    gl_Position=s.vp*vec4(p,1);
    if(s.up.w>0.)gl_Position.z=.05;
}
