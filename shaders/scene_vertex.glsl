layout(location = 0) in vec3 inPosition;
#ifdef SHADOW_PASS
layout(push_constant) uniform ShadowProjection
{
    mat4 viewProjection;
}
light;
const vec3 inNormal = vec3(0);
#else
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec4 inTangent;
layout(location = 3) in vec4 inColor;
layout(location = 4) in vec2 inTexCoord;

layout(location = 0) out vec2 fragTexCoord;
layout(location = 1) out vec4 fragColor;
layout(location = 5) flat out vec4 fragTint;
layout(location = 2) out vec3 fragWorldPosition;
layout(location = 3) out vec3 fragWorldNormal;
layout(location = 4) out vec4 fragWorldTangent;

#include "camera.glsl"
#endif

#include "objects.glsl"

#ifndef SHADOW_PASS
vec3 safeNormalize(vec3 value, vec3 fallback)
{
    float lengthSquared = dot(value, value);
    if (lengthSquared <= 0.000000000001)
        return fallback;
    return value * inversesqrt(lengthSquared);
}

vec3 fallbackTangentForNormal(vec3 normal)
{
    if (abs(normal.z) < 0.999)
        return safeNormalize(cross(vec3(0.0, 0.0, 1.0), normal), vec3(1.0, 0.0, 0.0));
    return vec3(1.0, 0.0, 0.0);
}

#endif

void writeSceneVertex(ObjectData objectData, mat4 worldFromGeometry, mat3 modelBasis, float clothInfluence)
{
    vec3 localPosition = inPosition;
    vec3 localNormal = inNormal;
    // The displacement is relative to the unmorphed skin. Blend out authored
    // motion by the same weight that brings the simulated surface in.
    if (clothInfluence < 1.0 && objectData.morphRange.y != 0)
    {
        applyMorphs(objectData.morphRange, localPosition, localNormal);
        localPosition = mix(localPosition, inPosition, clothInfluence);
        localNormal = mix(localNormal, inNormal, clothInfluence);
    }
    vec4 worldPosition = worldFromGeometry * vec4(localPosition, 1.0);

#ifdef SHADOW_PASS
    gl_Position = light.viewProjection * worldPosition;
#else
    float      determinantValue = determinant(modelBasis);
    mat3       normalMatrix     = abs(determinantValue) > 0.00000001 ? transpose(inverse(modelBasis)) : mat3(1.0);

    gl_Position       = cam.proj * cam.view * worldPosition;
    fragTexCoord      = inTexCoord * objectData.uvTransform.xy + objectData.uvTransform.zw;
    fragColor         = vec4(inColor.rgb, 1.0) * objectData.tint;
    fragTint          = objectData.tint;
    fragWorldPosition = worldPosition.xyz;
    fragWorldNormal   = safeNormalize(normalMatrix * localNormal, vec3(0.0, 0.0, 1.0));

    vec3 worldTangent = safeNormalize(modelBasis * inTangent.xyz, fallbackTangentForNormal(fragWorldNormal));
    worldTangent      = worldTangent - fragWorldNormal * dot(worldTangent, fragWorldNormal);
    worldTangent      = safeNormalize(worldTangent, fallbackTangentForNormal(fragWorldNormal));
    float handedness  = inTangent.w * (determinantValue < 0.0 ? -1.0 : 1.0);
    fragWorldTangent  = vec4(worldTangent, handedness);
#endif
}
