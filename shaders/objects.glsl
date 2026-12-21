struct ObjectData
{
    mat4 model;
    vec4 uvTransform;
};

layout(set = 1, binding = 0) readonly buffer ObjectSSBO
{
    ObjectData objects[];
};
