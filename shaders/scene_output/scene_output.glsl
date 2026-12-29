layout(set = 0, binding = 0) uniform sampler2D sourceImage;
layout(push_constant) uniform SceneOutputPushConstants
{
    vec4 sourceRect;
    float exposure;
    float bloomStrength;
}
pc;

layout(location = 0) in vec2 fragUV;
layout(location = 0) out vec4 outColor;
