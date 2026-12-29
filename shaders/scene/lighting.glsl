// Light sampling is independent of the material's shading model.
vec3 sampleAmbientLight(vec3 normal)
{
    float skyWeight = clamp(normal.y * 0.5 + 0.5, 0.0, 1.0);
    return mix(cam.groundColor.rgb, cam.skyColor.rgb, skyWeight) * cam.lightingCountsAmbient.w;
}

float sampleLocalLight(vec3 position, vec4 positionRange, float falloff, out vec3 directionToLight)
{
    vec3 offset = positionRange.xyz - position;
    float distanceSquared = dot(offset, offset);
    float rangeSquared = positionRange.w * positionRange.w;
    if (distanceSquared >= rangeSquared)
        return 0.0;

    directionToLight = safeNormalize(offset, vec3(0.0, 0.0, 1.0));
    float normalizedSquared = distanceSquared / rangeSquared;
    float cutoff = 1.0 - normalizedSquared * normalizedSquared;
    return cutoff * cutoff / mix(1.0, max(distanceSquared, 0.01), falloff);
}

float spotConeAttenuation(float coneCos, float innerConeCos, float outerConeCos)
{
    if (innerConeCos <= outerConeCos + 0.00001)
        return coneCos >= innerConeCos ? 1.0 : 0.0;

    float t = saturate((coneCos - outerConeCos) / (innerConeCos - outerConeCos));
    return t * t * (3.0 - 2.0 * t);
}
