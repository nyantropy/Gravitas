#version 450

#include "scene_output.glsl"

void main()
{
    // Four bilinear taps cover a 4x4 block. Clamp them to the active camera region.
    vec2 texel = 1.0 / vec2(textureSize(sourceImage, 0));
    vec2 center = pc.sourceRect.xy + fragUV * pc.sourceRect.zw;
    vec2 first = pc.sourceRect.xy + 0.5 * texel;
    vec2 last = pc.sourceRect.xy + pc.sourceRect.zw - 0.5 * texel;
    vec3 glow = vec3(0.0);
    for (int y = -1; y <= 1; y += 2)
    {
        for (int x = -1; x <= 1; x += 2)
        {
            vec2 uv = clamp(center + vec2(x, y) * texel, first, last);
            vec3 color = texture(sourceImage, uv).rgb;
            float peak = max(color.r, max(color.g, color.b));
            glow += color * smoothstep(0.45, 1.35, peak);
        }
    }
    outColor = vec4(glow * 0.25, 1.0);
}
