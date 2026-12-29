#version 450

#include "scene_output.glsl"

layout(set = 0, binding = 1) uniform sampler2D bloomImage;

void main()
{
    vec2 sourceUV = pc.sourceRect.xy + fragUV * pc.sourceRect.zw;
    // Retain nearest-neighbor scene scaling even when the bloom sampler uses linear filtering.
    ivec2 size = textureSize(sourceImage, 0);
    outColor = texelFetch(sourceImage, clamp(ivec2(sourceUV * size), ivec2(0), size - 1), 0);
    if (pc.bloomStrength > 0.0)
    {
        // Bilinear filtering combines adjacent taps of a 5x5 Gaussian on the reduced image.
        vec2 stepUV = 1.4 / vec2(textureSize(bloomImage, 0));
        const float weights[3] = float[](0.30, 0.40, 0.30);
        vec3 glow = vec3(0.0);
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x)
                glow += texture(bloomImage, fragUV + vec2(x, y) * stepUV).rgb * weights[x + 1] * weights[y + 1];
        outColor.rgb += glow * pc.bloomStrength;
    }
    if (pc.exposure > 0.0)
    {
        // Leave the darker tones linear. Roll bright channels smoothly toward display white.
        const float shoulder = 0.6;
        const float headroom = 1.0 - shoulder;
        vec3 color = max(outColor.rgb * pc.exposure, vec3(0.0));
        vec3 highlights = max(color - shoulder, vec3(0.0));
        outColor.rgb = min(color, vec3(shoulder)) + headroom - headroom * headroom / (headroom + highlights);
    }
}
