#version 450

#include "scene_vertex.glsl"

layout(location = 5) in uvec4 inJoints;
layout(location = 6) in vec4 inWeights;
layout(location = 7) in uint instanceObjectIndex;
layout(location = 8) in vec4 clothDisplacementAndInfluence;
layout(location = 9) in vec4 clothRotation;

layout(std430, column_major, set = 4, binding = 0) readonly buffer SkinPalette
{
    mat4 matrices[];
}
skinPalette;

void main()
{
    ObjectData objectData = objects[instanceObjectIndex];
    mat4       skin = inWeights.x * skinPalette.matrices[inJoints.x] + inWeights.y * skinPalette.matrices[inJoints.y] +
                      inWeights.z * skinPalette.matrices[inJoints.z] + inWeights.w * skinPalette.matrices[inJoints.w];
    mat4 worldFromGeometry = objectData.model * skin;
    worldFromGeometry[3].xyz += mat3(objectData.model) * clothDisplacementAndInfluence.xyz;

    // Rotate the shading frame in model space without rotating the skinned position a second time.
    mat3 basis = mat3(worldFromGeometry);
    if (any(notEqual(clothRotation.xyz, vec3(0))))
    {
        for (int i = 0; i < 3; ++i)
        {
            vec3 axis = skin[i].xyz;
            vec3 t = 2.0 * cross(clothRotation.xyz, axis);
            basis[i] = mat3(objectData.model) * (axis + clothRotation.w * t + cross(clothRotation.xyz, t));
        }
    }
    writeSceneVertex(objectData, worldFromGeometry, basis, clothDisplacementAndInfluence.w);
}
