// Squared distance leaves nearby silhouettes clear and softens distant surfaces.
float fogVisibility(vec3 position)
{
    if (cam.fogColorDensity.w == 0.0)
        return 1.0;
    vec3 travel = (position - cam.cameraPosition.xyz) * cam.fogColorDensity.w;
    return exp(-dot(travel, travel));
}

vec4 applyDistanceFog(vec4 color, vec3 position)
{
    return vec4(mix(cam.fogColorDensity.rgb, color.rgb, fogVisibility(position)), color.a);
}
