#version 450

#include "scene_vertex.glsl"

layout(location = 5) in uvec4 inJoints;
layout(location = 6) in vec4 inWeights;
layout(location = 7) in uint instanceObjectIndex;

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
    writeSceneVertex(objectData, objectData.model * skin);
}
