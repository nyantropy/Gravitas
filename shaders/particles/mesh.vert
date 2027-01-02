#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec4 inTangent;
layout(location = 3) in vec4 inColor;
layout(location = 4) in vec2 inTexCoord;
layout(location = 5) in mat4 inModel;
layout(location = 9) in vec4 inInstanceColor;
layout(location = 10) in vec4 inUvTransform;

layout(location = 0) out vec2 fragTexCoord;
layout(location = 1) out vec3 fragColor;
layout(location = 2) out vec4 fragInstanceColor;

#include "camera.glsl"
#include "fog.glsl"

layout(location = 6) out vec2 clipDistances;

void main()
{
    float worldY = (inModel * vec4(inPosition, 1.0)).y;
    clipDistances = vec2(worldY - cam.heightClip.x, cam.heightClip.y - worldY);
    gl_Position       = cam.proj * cam.view * inModel * vec4(inPosition, 1.0);
    fragTexCoord      = inTexCoord * inUvTransform.xy + inUvTransform.zw;
    fragColor         = inColor.rgb;
    fragInstanceColor = inInstanceColor;
    fragInstanceColor.a *= fogVisibility(inModel[3].xyz);
}
