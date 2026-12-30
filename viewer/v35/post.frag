#version 450
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;
layout(set = 0, binding = 0) uniform sampler2D src;
layout(push_constant) uniform Push {
    float alpha;
    float gamma;
} pc;
void main() {
    vec4 sampled = texelFetch(src, ivec2(gl_FragCoord.xy), 0);
    vec3 rgb = pc.gamma > 0.5 ? pow(max(sampled.rgb, vec3(0.0)), vec3(1.0 / 2.2)) : sampled.rgb;
    color = vec4(rgb, pc.alpha);
}
