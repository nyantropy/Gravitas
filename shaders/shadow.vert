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
    gl_Position = light.viewProjection * objects[gl_InstanceIndex].model * vec4(inPosition, 1.0);
}
