#version 450

#include "scene_vertex.glsl"

layout(location = 5) in uvec4 inJoints;
layout(location = 6) in vec4 inWeights;
layout(location = 7) in uint instanceObjectIndex;
layout(location = 8) in uvec3 clothParticles;
layout(location = 9) in vec4 clothWeights;
layout(location = 10) in vec3 clothOffset;
layout(location = 11) in vec3 restX;
layout(location = 12) in vec3 restZ;

layout(std430, set = 4, binding = 0) readonly buffer SkinPalette
{
    // Four columns per joint, then one position and motion flag per particle.
    vec4 entries[];
}
skinPalette;

mat4 joint(uint index)
{
    uint base = 4 * index;
    return mat4(skinPalette.entries[base], skinPalette.entries[base + 1],
                skinPalette.entries[base + 2], skinPalette.entries[base + 3]);
}

bool surfaceFrame(vec3 edge, vec3 side, out mat3 frame)
{
    vec3 normal = cross(edge, side);
    if (dot(normal, normal) <= 1e-10 * dot(edge, edge) * dot(side, side))
        return false;
    vec3 x = normalize(edge);
    vec3 z = normalize(normal);
    frame = mat3(x, cross(z, x), z);
    return true;
}

#ifndef SHADOW_PASS
// Interpolate the shortest rotation from identity, preserving scale and shear in the skin.
mat3 weightedRotation(mat3 rotation, float weight)
{
    if (weight == 1.0)
        return rotation;

    vec3 axis = vec3(rotation[1].z - rotation[2].y, rotation[2].x - rotation[0].z, rotation[0].y - rotation[1].x);
    float cosine = clamp((rotation[0].x + rotation[1].y + rotation[2].z - 1.0) * 0.5, -1.0, 1.0);
    if (cosine < -0.9999)
    {
        // Near a half turn, recover the axis from the largest diagonal instead of dividing by sin(angle).
        int i = rotation[0].x > rotation[1].y ? 0 : 1;
        if (rotation[2].z > rotation[i][i])
            i = 2;
        vec3 stable = rotation[i] + transpose(rotation)[i];
        stable[i] -= 2.0 * cosine;
        axis = dot(stable, axis) < 0.0 ? -stable : stable;
    }
    else if (dot(axis, axis) < 1e-12)
        return mat3(1.0);

    axis = normalize(axis);
    float angle = weight * acos(cosine);
    mat3 skew = mat3(0, axis.z, -axis.y, -axis.z, 0, axis.x, axis.y, -axis.x, 0);
    return mat3(1.0) + sin(angle) * skew + (1.0 - cos(angle)) * (skew * skew);
}

#endif

void main()
{
    ObjectData objectData = objects[instanceObjectIndex];
    mat4 skin = inWeights.x * joint(inJoints.x) + inWeights.y * joint(inJoints.y) +
                inWeights.z * joint(inJoints.z) + inWeights.w * joint(inJoints.w);
    mat4 worldFromGeometry = objectData.model * skin;
    mat3 basis = mat3(worldFromGeometry);
    float influence = 0.0;
    if (clothWeights.w > 0.0)
    {
        vec4 a = skinPalette.entries[clothParticles.x];
        vec4 b = skinPalette.entries[clothParticles.y];
        vec4 c = skinPalette.entries[clothParticles.z];
        if (a.w + b.w + c.w > 0.0)
        {
            influence = clothWeights.w;
            // A collapsed face has no reliable orientation. Its barycentric translation still applies.
            mat3 frame = mat3(1.0);
            mat3 surface;
            if (dot(restZ, restZ) > 0.0 && surfaceFrame(b.xyz - a.xyz, c.xyz - a.xyz, surface))
                frame = surface * transpose(mat3(restX, cross(restZ, restX), restZ));

            // Only transfer the difference. Morphing and skinning already supply the animated garment.
            // The visible skin can follow different bones from the proxy, especially across a bent joint.
            vec3 position = mat3(a.xyz, b.xyz, c.xyz) * clothWeights.xyz + frame * clothOffset;
            vec3 displacement = position - (skin * vec4(inPosition, 1.0)).xyz;
            worldFromGeometry[3].xyz += mat3(objectData.model) * (influence * displacement);

#ifndef SHADOW_PASS
            // Rotate the shading frame in model space without rotating the skinned position a second time.
            // Blending joint matrices can introduce scale and shear. Extract a rotation before converting to a quaternion.
            // The shader interpolates that rotation directly in axis-angle form.
            mat3 skinFrame;
            if (surfaceFrame(skin[0].xyz, skin[1].xyz, skinFrame))
                basis = mat3(objectData.model) * weightedRotation(frame * transpose(skinFrame), influence) * mat3(skin);
#endif
        }
    }
    writeSceneVertex(objectData, worldFromGeometry, basis, influence);
}
