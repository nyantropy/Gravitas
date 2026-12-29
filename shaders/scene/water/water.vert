#version 450

#include "camera.glsl"
#include "objects.glsl"
#include "water.glsl"

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec4 inTangent;
layout(location = 3) in vec4 inColor;
layout(location = 4) in vec2 inTexCoord;
layout(location = 5) in uint instanceObjectIndex;

layout(location = 0) out vec2 texCoord;
layout(location = 1) out vec4 tint;
layout(location = 2) out vec3 position;
layout(location = 3) out vec3 normal;
layout(location = 4) out vec4 tangent;

void main()
{
    ObjectData object = objects[instanceObjectIndex];
    vec3 localPosition = inPosition;
    vec3 localNormal = inNormal;
    applyMorphs(object.morphRange, localPosition, localNormal);
    mat3 basis = mat3(object.model);
    normal = normalize(transpose(inverse(basis)) * localNormal);
    tangent = vec4(normalize(basis * inTangent.xyz), inTangent.w * sign(determinant(basis)));
    position = (object.model * vec4(localPosition, 1.0)).xyz;
    texCoord = inTexCoord * object.uvTransform.xy + object.uvTransform.zw;
    tint = inColor * object.tint;

    float time = water.refractionFoamTime.z;
    vec2 drift = texCoord - time * water.flowDisplacementTurbulence.xy;
    float wave = 0.55 * sin(dot(drift, vec2(5.1, 7.3)) + time * 0.79)
               + 0.30 * sin(dot(drift, vec2(-11.0, 4.1)) - time * 1.13)
               + 0.15 * sin(dot(drift, vec2(19.2, 14.8)) + time * 1.87);
    // Edge vertices can move laterally as a sheet tears into smaller streams.
    float flutter = (1.0 - tint.a) * water.flowDisplacementTurbulence.w;
    vec3 offset = normal * wave + tangent.xyz * flutter * sin(drift.y * 12.0 + texCoord.x * 17.0);
    position += water.flowDisplacementTurbulence.z * offset / max(1.0, length(offset));
    gl_Position = cam.proj * cam.view * vec4(position, 1.0);
}
