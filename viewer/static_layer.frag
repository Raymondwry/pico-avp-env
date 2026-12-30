#version 450
layout(set=0,binding=0) uniform sampler2D radiance;
layout(set=1,binding=0) uniform sampler2D visibility;
layout(location=0) out vec4 color;
void main() {
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    float z = texelFetch(visibility, pixel, 0).r;
    if (z >= 1.0) discard;
    gl_FragDepth = z;
    color = texelFetch(radiance, pixel, 0);
}
