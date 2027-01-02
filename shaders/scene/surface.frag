#version 450

layout(location = 0) in vec2 fragTexCoord;
layout(location = 1) in vec4 fragColor;
layout(location = 2) in vec3 fragWorldPosition;
layout(location = 3) in vec3 fragWorldNormal;
layout(location = 4) in vec4 fragWorldTangent;
layout(location = 0) out vec4 outColor;

#include "camera.glsl"
#include "point_lights.glsl"
#include "fog.glsl"

layout(set = 2, binding = 0) uniform sampler2D baseColorSampler;
layout(set = 2, binding = 1) uniform sampler2D metallicRoughnessSampler;
layout(set = 2, binding = 2) uniform sampler2D normalSampler;
layout(set = 2, binding = 3) uniform sampler2D ambientOcclusionSampler;
layout(set = 2, binding = 4) uniform sampler2D emissiveSampler;
layout(set = 2, binding = 5) uniform sampler2D toonRampSampler;

layout(set = 3, binding = 0) uniform samplerCube environmentIrradianceSampler;
layout(set = 3, binding = 1) uniform samplerCube environmentSpecularSampler;
layout(set = 3, binding = 2) uniform sampler2D environmentBrdfSampler;
layout(set = 3, binding = 3) uniform sampler2DShadow spotDepth;
layout(set = 3, binding = 4) uniform sampler2DShadow pointDepth0;
layout(set = 3, binding = 5) uniform sampler2DShadow pointDepth1;

layout(push_constant) uniform PushConstants
{
    ivec4 materialFlags;
    vec4  baseColor;
    vec4  surfaceFactors;
    vec4  emissiveFactorStrength;
    vec4  toonRim;
    vec4  toonHighlights;
}
pc;

#include "scene_color.glsl"

const float PI                                 = 3.14159265358979323846;
const float EPSILON                            = 0.00001;
const float MIN_ROUGHNESS                      = 0.04;
const int   FEATURE_BASE_COLOR_TEXTURE         = 1 << 0;
const int   FEATURE_METALLIC_ROUGHNESS_TEXTURE = 1 << 1;
const int   FEATURE_NORMAL_TEXTURE             = 1 << 2;
const int   FEATURE_AMBIENT_OCCLUSION_TEXTURE  = 1 << 3;
const int   FEATURE_EMISSIVE_TEXTURE           = 1 << 4;
const int   FEATURE_TOON_SHADING               = 1 << 5;

bool hasFeature(int feature)
{
    return (pc.materialFlags.y & feature) != 0;
}

float saturate(float value)
{
    return clamp(value, 0.0, 1.0);
}

vec3 safeNormalize(vec3 value, vec3 fallback)
{
    float lengthSquared = dot(value, value);
    if (lengthSquared <= 0.000000000001)
        return fallback;
    return value * inversesqrt(lengthSquared);
}

vec3 fresnelSchlick(float cosTheta, vec3 f0)
{
    return f0 + (vec3(1.0) - f0) * pow(1.0 - saturate(cosTheta), 5.0);
}

vec3 fresnelSchlickRoughness(float cosTheta, vec3 f0, float roughness)
{
    vec3 upper = max(vec3(1.0 - clamp(roughness, MIN_ROUGHNESS, 1.0)), f0);
    return f0 + (upper - f0) * pow(1.0 - saturate(cosTheta), 5.0);
}

float distributionGGX(float nDotH, float roughness)
{
    float r            = clamp(roughness, MIN_ROUGHNESS, 1.0);
    float alpha        = r * r;
    float alphaSquared = alpha * alpha;
    float denominator  = nDotH * nDotH * (alphaSquared - 1.0) + 1.0;
    return alphaSquared / max(PI * denominator * denominator, EPSILON);
}

float geometrySchlickGGX(float nDot, float roughness)
{
    float r = clamp(roughness, MIN_ROUGHNESS, 1.0) + 1.0;
    float k = (r * r) / 8.0;
    return nDot / max(nDot * (1.0 - k) + k, EPSILON);
}

float geometrySmith(float nDotV, float nDotL, float roughness)
{
    return geometrySchlickGGX(nDotV, roughness) * geometrySchlickGGX(nDotL, roughness);
}

bool receivesDirectLight(vec3 normal, vec3 viewDirection, vec3 lightDirection)
{
    // The dark end of a toon ramp can still contribute under backlighting.
    return hasFeature(FEATURE_TOON_SHADING) || (dot(normal, lightDirection) > 0.0 && dot(normal, viewDirection) > 0.0);
}

vec3 evaluateDirectLight(vec3  baseRgb,
                         vec3  normal,
                         vec3  viewDirection,
                         vec3  lightDirection,
                         vec3  radiance,
                         float metallic,
                         float roughness)
{
    float nDotL = saturate(dot(normal, lightDirection));
    float nDotV = saturate(dot(normal, viewDirection));
    bool toon = hasFeature(FEATURE_TOON_SHADING);

    vec3 halfDirection = safeNormalize(lightDirection + viewDirection, lightDirection);
    float nDotH = saturate(dot(normal, halfDirection));
    if (toon)
    {
        // Sample texel centers so a repeating material sampler never wraps the ends of the ramp.
        float width = float(textureSize(toonRampSampler, 0).x);
        float band = saturate(dot(normal, lightDirection) * 0.5 + 0.5 + pc.toonHighlights.x);
        float u = (band * (width - 1.0) + 0.5) / width;
        vec3 ramp = textureLod(toonRampSampler, vec2(u, 0.5), 0.0).rgb;

        float threshold = pc.toonHighlights.y;
        float softness = pc.toonHighlights.z;
        float highlight = smoothstep(threshold - softness, threshold + softness, nDotH);
        vec3 gloss = mix(vec3(1.0), baseRgb, metallic) * (1.0 - roughness) * pc.toonHighlights.w;
        return (baseRgb * ramp + gloss * highlight * nDotL) * max(radiance, vec3(0.0)) / PI;
    }

    float hDotV = saturate(dot(halfDirection, viewDirection));

    vec3  f0           = mix(vec3(0.04), max(baseRgb, vec3(0.0)), metallic);
    vec3  fresnel      = fresnelSchlick(hDotV, f0);
    float distribution = distributionGGX(nDotH, roughness);
    float geometry     = geometrySmith(nDotV, nDotL, roughness);
    vec3  specular     = (distribution * geometry * fresnel) / max(4.0 * nDotV * nDotL, EPSILON);

    vec3 kd      = (vec3(1.0) - fresnel) * (1.0 - metallic);
    vec3 diffuse = kd * baseRgb / PI;
    return (diffuse + specular) * max(radiance, vec3(0.0)) * nDotL;
}

#include "lighting.glsl"

vec3 rotateEnvironmentDirectionY(vec3 direction, float rotationRadians)
{
    vec3  d = safeNormalize(direction, vec3(0.0, 0.0, 1.0));
    float c = cos(rotationRadians);
    float s = sin(rotationRadians);
    return safeNormalize(vec3(d.x * c - d.z * s, d.y, d.x * s + d.z * c), d);
}

vec3 fallbackTangentForNormal(vec3 normal)
{
    if (abs(normal.z) < 0.999)
        return safeNormalize(cross(vec3(0.0, 0.0, 1.0), normal), vec3(1.0, 0.0, 0.0));
    return vec3(1.0, 0.0, 0.0);
}

vec3 decodeTangentNormal(vec3 encodedNormal, float normalScale)
{
    vec3 tangentNormal = encodedNormal * 2.0 - 1.0;
    tangentNormal.xy *= normalScale;
    return safeNormalize(tangentNormal, vec3(0.0, 0.0, 1.0));
}

vec3 applyNormalMap(vec3 geometricNormal, vec4 worldTangent)
{
    if (!hasFeature(FEATURE_NORMAL_TEXTURE))
        return geometricNormal;

    vec3 normal       = safeNormalize(geometricNormal, vec3(0.0, 0.0, 1.0));
    vec3 tangent      = safeNormalize(worldTangent.xyz, fallbackTangentForNormal(normal));
    tangent           = tangent - normal * dot(tangent, normal);
    tangent           = safeNormalize(tangent, fallbackTangentForNormal(normal));
    vec3 bitangent    = safeNormalize(cross(normal, tangent) * worldTangent.w, vec3(0.0, 1.0, 0.0));
    vec3 mappedNormal = decodeTangentNormal(texture(normalSampler, fragTexCoord).rgb, pc.surfaceFactors.z);
    return safeNormalize(mat3(tangent, bitangent, normal) * mappedNormal, normal);
}

vec3 evaluateEnvironmentIbl(
    vec3 baseRgb, vec3 normal, vec3 viewDirection, float metallic, float roughness, float ambientOcclusion)
{
    float enabled   = cam.environmentParameters.z >= 0.5 ? 1.0 : 0.0;
    float intensity = max(cam.environmentParameters.x, 0.0) * enabled;
    if (intensity <= 0.0)
        return vec3(0.0);

    float rotation = cam.environmentParameters.y;
    float nDotV    = saturate(dot(normal, viewDirection));
    vec3  f0       = mix(vec3(0.04), max(baseRgb, vec3(0.0)), metallic);
    vec3  fresnel  = fresnelSchlickRoughness(nDotV, f0, roughness);
    vec3  kd       = (vec3(1.0) - fresnel) * (1.0 - metallic);

    vec3 irradianceDirection = rotateEnvironmentDirectionY(normal, rotation);
    vec3 irradiance          = texture(environmentIrradianceSampler, irradianceDirection).rgb * intensity;
    vec3 diffuse             = kd * baseRgb * irradiance * ambientOcclusion;

    vec3  reflectionDirection = reflect(-viewDirection, normal);
    vec3  specularDirection   = rotateEnvironmentDirectionY(reflectionDirection, rotation);
    float maxEnvironmentMip   = max(cam.environmentParameters.w, 0.0);
    float lod                 = clamp(roughness, MIN_ROUGHNESS, 1.0) * maxEnvironmentMip;
    vec3  prefiltered         = textureLod(environmentSpecularSampler, specularDirection, lod).rgb * intensity;
    vec2  brdf                = texture(environmentBrdfSampler, vec2(nDotV, roughness)).rg;
    vec3  specular            = prefiltered * (fresnel * brdf.x + brdf.y);
    return max(diffuse + specular, vec3(0.0));
}

vec3 evaluateAmbientFallback(
    vec3 baseRgb, vec3 normal, vec3 viewDirection, float metallic, float roughness, float ambientOcclusion)
{
    float environmentEnabled   = cam.environmentParameters.z >= 0.5 ? 1.0 : 0.0;
    float environmentIntensity = max(cam.environmentParameters.x, 0.0) * environmentEnabled;
    if (environmentIntensity > 0.0)
        return vec3(0.0);

    float nDotV   = saturate(dot(normal, viewDirection));
    vec3  f0      = mix(vec3(0.04), max(baseRgb, vec3(0.0)), metallic);
    vec3  fresnel = fresnelSchlickRoughness(nDotV, f0, roughness);
    vec3  kd      = (vec3(1.0) - fresnel) * (1.0 - metallic);
    return max(kd * baseRgb * sampleAmbientLight(normal) * ambientOcclusion, vec3(0.0));
}

// Each 90-degree face uses the axes in ShadowExtraction.cpp, in +X, -X, +Y, -Y, +Z, -Z order.
float pointShadowVisibility(sampler2DShadow atlas, vec4 positionRange)
{
    vec3 ray = fragWorldPosition - positionRange.xyz;
    vec3 axis = abs(ray);
    float distanceOnAxis = max(max(axis.x, axis.y), axis.z);
    const float nearPlane = 0.05; // ShadowNearPlane
    if (distanceOnAxis <= nearPlane)
        return 1.0;

    int face;
    vec2 plane;
    if (axis.x == distanceOnAxis)
    {
        face = ray.x > 0.0 ? 0 : 1;
        plane = vec2(ray.x > 0.0 ? -ray.z : ray.z, -ray.y);
    }
    else if (axis.y == distanceOnAxis)
    {
        face = ray.y > 0.0 ? 2 : 3;
        plane = vec2(ray.x, ray.y > 0.0 ? ray.z : -ray.z);
    }
    else
    {
        face = ray.z > 0.0 ? 4 : 5;
        plane = vec2(ray.z > 0.0 ? ray.x : -ray.x, -ray.y);
    }

    // Match the projected Vulkan depth and keep filter taps inside this face.
    float depth = positionRange.w / (positionRange.w - nearPlane) * (1.0 - nearPlane / distanceOnAxis);
    vec2 extent = vec2(textureSize(atlas, 0));
    vec2 size = extent / (vec2(3.0, 2.0) * max(cam.shadowIndices.w, 1));
    vec2 origin = vec2(face % 3, face / 3) * size;
    vec2 pixel = (plane / distanceOnAxis * 0.5 + 0.5) * size;
    if (cam.shadowIndices.w > 0)
    {
        vec2 tap = clamp(pixel, vec2(0.5), size - 0.5);
        return textureLod(atlas, vec3((origin + tap) / extent, depth), 0.0);
    }
    float visibility = 0.0;
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x)
        {
            vec2 tap = clamp(pixel + vec2(x, y), vec2(0.5), size - 0.5);
            visibility += textureLod(atlas, vec3((origin + tap) / extent, depth), 0.0);
        }
    return visibility / 9.0;
}

void accumulatePointLight(inout vec3 direct, uint i, bool useStorage, vec3 baseRgb, vec3 normal,
                          vec3 viewDirection, float metallic, float roughness)
{
    vec4 positionRange = useStorage ? points.lights[i].positionRange : cam.pointPositionRange[i];
    float falloff = useStorage ? points.lights[i].falloff.x : cam.pointFalloff[i / 4u][i % 4u];
    vec3 directionToLight;
    float attenuation = sampleLocalLight(fragWorldPosition, positionRange, falloff, directionToLight);
    if (attenuation <= 0.0)
        return;

    directionToLight = safeNormalize(directionToLight, vec3(0.0, 0.0, 1.0));
    if (!receivesDirectLight(normal, viewDirection, directionToLight))
        return;

    if (int(i) == cam.shadowIndices.y)
        attenuation *= pointShadowVisibility(pointDepth0, positionRange);
    else if (int(i) == cam.shadowIndices.z)
        attenuation *= pointShadowVisibility(pointDepth1, positionRange);
    if (attenuation == 0.0)
        return;

    // Fetch color only for lights whose range reaches the fragment.
    vec4 color = useStorage ? points.lights[i].colorIntensity : cam.pointColorIntensity[i];
    vec3 radiance = max(color.rgb, vec3(0.0)) * max(color.w, 0.0) * attenuation;
    direct += evaluateDirectLight(baseRgb, normal, viewDirection, directionToLight, radiance, metallic, roughness);
}

void main()
{
    if (fragWorldPosition.y < cam.heightClip.x || fragWorldPosition.y > cam.heightClip.y)
        discard;
    if (pc.materialFlags.x != 0)
    {
        outColor = applyDistanceFog(sceneBaseColor(baseColorSampler), fragWorldPosition);
        return;
    }

    vec4 base = sceneBaseColor(baseColorSampler);
    vec3 metallicRoughnessSample = hasFeature(FEATURE_METALLIC_ROUGHNESS_TEXTURE)
        ? texture(metallicRoughnessSampler, fragTexCoord).rgb : vec3(1.0);
    float metallic  = clamp(pc.surfaceFactors.x * metallicRoughnessSample.b, 0.0, 1.0);
    float roughness = clamp(pc.surfaceFactors.y * metallicRoughnessSample.g, MIN_ROUGHNESS, 1.0);
    float ambientOcclusionSample =
        hasFeature(FEATURE_AMBIENT_OCCLUSION_TEXTURE)
            ? texture(ambientOcclusionSampler, fragTexCoord).r
            : metallicRoughnessSample.r;
    float ambientOcclusion = mix(1.0, ambientOcclusionSample, clamp(pc.surfaceFactors.w, 0.0, 1.0));
    vec3 emissiveSample = hasFeature(FEATURE_EMISSIVE_TEXTURE) ? texture(emissiveSampler, fragTexCoord).rgb : vec3(1.0);
    vec3 emissive       = pc.emissiveFactorStrength.rgb * max(pc.emissiveFactorStrength.w, 0.0) * emissiveSample;

    vec3 normal           = applyNormalMap(safeNormalize(fragWorldNormal, vec3(0.0, 0.0, 1.0)), fragWorldTangent);
    vec3 viewDirection    = safeNormalize(cam.cameraPosition.xyz - fragWorldPosition, vec3(0.0, 0.0, 1.0));
    // Two-sided hair cards can present either side to the viewer.
    if (hasFeature(FEATURE_TOON_SHADING) && dot(normal, viewDirection) < 0.0)
        normal = -normal;
    int  directionalCount = min(int(cam.lightingCountsAmbient.x + 0.5), MAX_DIRECTIONAL_LIGHTS);
    int  pointCount       = int(cam.lightingCountsAmbient.y + 0.5);
    int  spotCount        = min(int(cam.lightingCountsAmbient.z + 0.5), MAX_SPOT_LIGHTS);

    vec3 direct = vec3(0.0);
    for (int i = 0; i < directionalCount; ++i)
    {
        vec3 directionToLight = cam.directionalDirectionIntensity[i].xyz;
        directionToLight = safeNormalize(directionToLight, vec3(0.0, 0.0, 1.0));
        if (!receivesDirectLight(normal, viewDirection, directionToLight))
            continue;

        vec3 radiance = max(cam.directionalColor[i].rgb, vec3(0.0)) * max(cam.directionalDirectionIntensity[i].w, 0.0);
        direct += evaluateDirectLight(base.rgb, normal, viewDirection, directionToLight, radiance, metallic, roughness);
    }

    if (pointCount <= MAX_POINT_LIGHTS)
    {
        for (int i = 0; i < pointCount; ++i)
            accumulatePointLight(direct, uint(i), false, base.rgb, normal, viewDirection, metallic, roughness);
    }
    else if (points.words == 0u)
    {
        for (int i = 0; i < pointCount; ++i)
            accumulatePointLight(direct, uint(i), true, base.rgb, normal, viewDirection, metallic, roughness);
    }
    else
    {
        uvec2 tile = (uvec2(gl_FragCoord.xy) - points.viewport.xy) / TILE_SIZE;
        tile = min(tile, uvec2(points.columns, points.rows) - 1u);
        uint screen = (DEPTH_SLICES + tile.y * points.columns + tile.x) * points.words;
        float z = -(cam.view * vec4(fragWorldPosition, 1.0)).z;
        float slice = (log2(max(z, 0.5)) + 1.0) * SLICES_PER_OCTAVE;
        uint depth = uint(min(slice, float(DEPTH_SLICES - 1u))) * points.words;
        for (uint word = 0u; word < points.words; ++word)
        {
            uint mask = points.masks[screen + word] & points.masks[depth + word];
            // Visit surviving lights in selection order to preserve accumulation.
            while (mask != 0u)
            {
                uint i = word * 32u + uint(findLSB(mask));
                mask &= mask - 1u;
                accumulatePointLight(direct, i, true, base.rgb, normal, viewDirection, metallic, roughness);
            }
        }
    }

    for (int i = 0; i < spotCount; ++i)
    {
        vec3 directionToLight;
        float distanceAttenuation = sampleLocalLight(fragWorldPosition, cam.spotPositionRange[i],
                                                     cam.spotOuterCone[i].y, directionToLight);
        if (distanceAttenuation <= 0.0)
            continue;

        vec3  directionFromLightToFragment = -directionToLight;
        vec3  spotDirection                = safeNormalize(cam.spotDirectionIntensity[i].xyz, vec3(0.0, 0.0, -1.0));
        float coneCos                      = dot(directionFromLightToFragment, spotDirection);
        float coneAttenuation = spotConeAttenuation(coneCos, cam.spotColorInnerCone[i].w, cam.spotOuterCone[i].x);
        if (coneAttenuation <= 0.0)
            continue;

        directionToLight = safeNormalize(directionToLight, vec3(0.0, 0.0, 1.0));
        if (!receivesDirectLight(normal, viewDirection, directionToLight))
            continue;

        if (i == cam.shadowIndices.x)
        {
            vec4 clip = cam.shadowViewProjection * vec4(fragWorldPosition, 1.0);
            vec3 projected = clip.xyz / clip.w;
            if (projected.z >= 0.0 && projected.z <= 1.0)
            {
                vec2 uv = projected.xy * 0.5 + 0.5;
                vec2 texel = 1.0 / vec2(textureSize(spotDepth, 0));
                float visibility = 0.0;
                if (cam.shadowIndices.w > 0)
                {
                    vec2 limit = vec2(1.0 / cam.shadowIndices.w);
                    vec2 tap = clamp(uv * limit, 0.5 * texel, limit - 0.5 * texel);
                    visibility = textureLod(spotDepth, vec3(tap, projected.z), 0.0);
                }
                else
                {
                    for (int y = -1; y <= 1; ++y)
                        for (int x = -1; x <= 1; ++x)
                            visibility += textureLod(spotDepth, vec3(uv + vec2(x, y) * texel, projected.z), 0.0);
                    visibility /= 9.0;
                }
                if (visibility == 0.0)
                    continue;
                coneAttenuation *= visibility;
            }
        }

        vec3 radiance = max(cam.spotColorInnerCone[i].rgb, vec3(0.0)) * max(cam.spotDirectionIntensity[i].w, 0.0) *
                        distanceAttenuation * coneAttenuation;
        direct += evaluateDirectLight(base.rgb, normal, viewDirection, directionToLight, radiance, metallic, roughness);
    }

    vec3 ibl     = evaluateEnvironmentIbl(base.rgb, normal, viewDirection, metallic, roughness, ambientOcclusion);
    vec3 ambient = evaluateAmbientFallback(base.rgb, normal, viewDirection, metallic, roughness, ambientOcclusion);
    if (hasFeature(FEATURE_TOON_SHADING))
    {
        // Keep the ramp's hue when several bright lights overlap.
        float peak = max(direct.r, max(direct.g, direct.b));
        direct /= 1.0 + max(peak - 0.50, 0.0);
    }
    vec3 lighting = direct + ibl + ambient;
    if (hasFeature(FEATURE_TOON_SHADING))
    {
        float edge = pow(1.0 - saturate(dot(normal, viewDirection)), pc.toonRim.w);
        lighting += pc.toonRim.rgb * edge;
    }
    vec4 shaded = vec4(max(lighting + emissive, vec3(0.0)), base.a);
    outColor = applyDistanceFog(shaded, fragWorldPosition);
}
