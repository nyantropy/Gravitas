#version 450

#include "scene_vertex.glsl"

layout(location = 5) in uint instanceObjectIndex;

void main()
{
    ObjectData objectData = objects[instanceObjectIndex];
    writeSceneVertex(objectData, objectData.model, mat3(objectData.model), 0.0);
}
