layout(location = 5) flat in vec4 fragTint;

// materialFlags.z follows MaterialColorSource. Opacity is independent of the RGB source.
vec4 sceneBaseColor(sampler2D image)
{
    if (pc.materialFlags.x != 0)
        return pc.baseColor * fragColor;

    vec4 texel = texture(image, fragTexCoord);
    if (texel.a < 0.1)
        discard;
    const int solid = 1;
    const int vertex = 2;
    const int textureOnly = 3;
    int source = pc.materialFlags.z;
    if (source == solid || source == vertex)
        texel.rgb = vec3(1.0);
    return pc.baseColor * texel * ((source == solid || source == textureOnly) ? fragTint : fragColor);
}
