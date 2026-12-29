#version 450

layout(location = 0) in vec3 inPosition;
#include "objects.glsl"

layout(push_constant) uniform ShadowProjection
{
    mat4 viewProjection;
}
light;

void main()
{
    ObjectData object = objects[gl_InstanceIndex];
    vec3 localPosition = inPosition;
    vec3 unusedNormal = vec3(0);
    applyMorphs(object.morphRange, localPosition, unusedNormal);
    gl_Position = light.viewProjection * object.model * vec4(localPosition, 1.0);
}
