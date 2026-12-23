struct ObjectData
{
    mat4 model;
    vec4 uvTransform;
    vec4 tint;
};

layout(set = 1, binding = 0) readonly buffer ObjectSSBO
{
    ObjectData objects[];
};
