struct ObjectData
{
    mat4 model;
    vec4 uvTransform;
    vec4 tint;
    uvec2 morphRange;
};

layout(set = 1, binding = 0) readonly buffer ObjectSSBO
{
    ObjectData objects[];
};

struct MorphDelta
{
    vec4 position;
    vec4 normal;
};

struct MorphInfluence
{
    uint firstDelta;
    float weight;
};

layout(std430, set = 1, binding = 1) readonly buffer MorphDeltas
{
    MorphDelta deltas[];
};

layout(std430, set = 1, binding = 2) readonly buffer MorphWeights
{
    MorphInfluence influences[];
};

void applyMorphs(uvec2 range, inout vec3 position, inout vec3 normal)
{
    for (uint i = 0; i < range.y; ++i)
    {
        MorphInfluence influence = influences[range.x + i];
        MorphDelta delta = deltas[influence.firstDelta + uint(gl_VertexIndex)];
        position += influence.weight * delta.position.xyz;
        normal += influence.weight * delta.normal.xyz;
    }
}
