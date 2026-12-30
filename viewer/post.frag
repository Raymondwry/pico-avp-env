#version 450
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;
#ifdef TILE_HDR
layout(input_attachment_index = 0, set = 0, binding = 0) uniform subpassInput src;
#else
layout(set = 0, binding = 0) uniform sampler2D src;
#endif
layout(push_constant) uniform Push {
    float alpha;
    float gamma;
    float night;
} pc;
void main() {
#ifdef TILE_HDR
    vec4 sampled = subpassLoad(src);
#else
    vec4 sampled = texelFetch(src, ivec2(gl_FragCoord.xy), 0);
#endif
    // Keep dark and mid tones linear. Compress peaks with a continuous
    // slope and a common RGB scale to preserve hue.
    vec3 rgb = max(sampled.rgb, vec3(0.0));
    // Daylight response estimated from aligned simulator pairs. No
    // validated reference for night, so retain its existing exposure.
    float y = dot(rgb, vec3(.2126,.7152,.0722));
    float response = .81 * (y + .001) / (y + .014) / (1.0 + .16*y);
    rgb *= mix(response,1.,pc.night);
    float peak = max(rgb.r, max(rgb.g, rgb.b));
    if (peak > 0.72) {
        float mapped = 1.0 - 0.28 * exp((0.72 - peak) / 0.28);
        rgb *= mapped / peak;
    }
    if (pc.gamma > 0.5)
        rgb = mix(1.055 * pow(rgb, vec3(1.0/2.4)) - 0.055, 12.92 * rgb,
                  lessThanEqual(rgb, vec3(0.0031308)));
    color = vec4(rgb, pc.alpha);
}
