#version 450

layout(set = 0, binding = 0) uniform sampler2D sourceImage;
layout(push_constant) uniform SceneOutputPushConstants
{
    vec4 sourceRect;
    float exposure;
}
pc;

layout(location = 0) in vec2 fragUV;
layout(location = 0) out vec4 outColor;

void main()
{
    vec2 sourceUV = pc.sourceRect.xy + fragUV * pc.sourceRect.zw;
    outColor = texture(sourceImage, sourceUV);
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
