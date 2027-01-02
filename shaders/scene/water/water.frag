#version 450

#include "camera.glsl"
#include "fog.glsl"
#include "water.glsl"

layout(location = 0) in vec2 texCoord;
layout(location = 1) in vec4 tint;
layout(location = 2) in vec3 position;
layout(location = 3) in vec3 normal;
layout(location = 4) in vec4 tangent;
layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 2) uniform sampler2D flowMap;
layout(set = 3, binding = 0) uniform sampler2D sceneColor;
layout(set = 3, binding = 1) uniform sampler2D sceneDepth;

// Invert Vulkan's [0,1] projection at the two samples being compared.
float viewDistance(float z)
{
    return (cam.proj[3][2] - z * cam.proj[3][3]) / (cam.proj[2][2] - z * cam.proj[2][3]);
}

void main()
{
    if (position.y < cam.heightClip.x || position.y > cam.heightClip.y)
        discard;
    vec2 velocity = water.flowDisplacementTurbulence.xy;
    float turbulence = water.flowDisplacementTurbulence.w;
    float time = water.refractionFoamTime.z;
    vec2 drift = texCoord - velocity * time;
    // A broad moving current bends the finer ripples without translating the entire surface in lockstep.
    vec4 current = texture(flowMap, drift * 0.53 + vec2(0.018, 0.013) * time);
    drift += (current.xy - 0.5) * 0.16 * turbulence;
    vec4 swell = texture(flowMap, drift + vec2(0.026, -0.019) * time);
    vec2 bend = (swell.xy - 0.5) * (0.055 + 0.11 * turbulence);
    vec4 ripple = texture(flowMap, 2.67 * drift + bend + vec2(-0.063, 0.038) * time);
    vec4 detail = texture(flowMap, drift * 6.7 - 1.8 * bend + vec2(0.043, 0.055) * time);
    float crest = dot(vec3(swell.a, ripple.a, detail.a), vec3(0.45, 0.35, 0.20));
    float edge = tint.a + ((crest - 0.5) * 1.95 + (current.a - 0.5) * 0.75) * (1.0 - tint.a);
    if (edge < 0.16)
        discard;

    vec3 face = normalize(normal) * (gl_FrontFacing ? 1.0 : -1.0);
    vec3 across = normalize(tangent.xyz);
    vec3 along = cross(face, across) * tangent.w;
    vec2 slope = (swell.xy + ripple.xy * 0.63 + detail.xy * 0.3 - vec2(0.965)) * (0.53 + turbulence);
    vec3 N = normalize(face + across * slope.x + along * slope.y);
    vec3 V = normalize(cam.cameraPosition.xyz - position);
    float fresnel = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 4.0);

    // Stay inside this view, and reject distorted samples that pull foreground objects into the water.
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    float distanceHere = viewDistance(gl_FragCoord.z);
    float gap = max(viewDistance(texelFetch(sceneDepth, pixel, 0).r) - distanceHere, 0.0);
    vec2 offset = (mat3(cam.view) * (N - face)).xy * water.viewport.w * water.refractionFoamTime.x;
    vec2 refracted = clamp(gl_FragCoord.xy + offset * smoothstep(0.0, 0.38, gap),
                           water.viewport.xy + 0.5, water.viewport.xy + water.viewport.zw - 0.5);
    ivec2 samplePixel = ivec2(refracted);
    float behind = texelFetch(sceneDepth, samplePixel, 0).r;
    if (behind <= gl_FragCoord.z)
        samplePixel = pixel;
    else
        gap = max(viewDistance(behind) - distanceHere, 0.0);
    vec3 background = texelFetch(sceneColor, samplePixel, 0).rgb;

    float depth = 1.0 - exp(-gap * water.deepColorAbsorption.w);
    vec3 body = mix(water.baseColor.rgb, water.deepColorAbsorption.rgb, depth);
    float aeration = turbulence * smoothstep(0.24, 0.73, 0.48 * current.a + 0.52 * crest);
    body = mix(body, vec3(0.35, 0.82, 0.92), 0.75 * aeration);
    vec3 sky = cam.skyColor.rgb * vec3(0.16, 0.36, 0.46);
    vec3 glint = vec3(0.0);
    vec3 diffuse = mix(cam.groundColor.rgb, cam.skyColor.rgb, 0.5 + 0.5 * N.y) * cam.lightingCountsAmbient.w;
    for (int i = 0; i < int(cam.lightingCountsAmbient.x); ++i)
    {
        vec4 light = cam.directionalDirectionIntensity[i];
        float facing = max(dot(N, light.xyz), 0.0);
        float highlight = max(dot(reflect(-light.xyz, N), V), 0.0);
        vec3 radiance = cam.directionalColor[i].rgb * light.w;
        glint += smoothstep(0.982, 0.997, highlight) * radiance * facing;
        diffuse += radiance * facing;
    }

    float contact = 1.0 - smoothstep(0.02, 0.29, gap);
    float froth = crest + 0.16 * (detail.a - 0.5) + 0.46 * contact + 0.14 * (1.0 - tint.a);
    float threshold = 0.91 - 0.70 * water.refractionFoamTime.y;
    float foam = smoothstep(threshold - 0.056, threshold + 0.046, froth);
    vec3 color = body * (0.52 + 0.48 * diffuse + 0.82 * (crest - 0.5));
    color = mix(color, sky, fresnel * 0.55);
    color += vec3(0.48, 0.72, 0.75) * glint;
    color = mix(color, vec3(0.89, 1.21, 1.3) * (0.87 + diffuse * 0.35), foam);
    color = applyDistanceFog(vec4(color * tint.rgb, 1.0), position).rgb;
    float opacity = mix(water.baseColor.a, 1.0, max(foam, max(fresnel, depth * 0.57)));
    // Partial edge coverage leaves earlier layers of water visible.
    outColor = vec4(mix(background, color, opacity), smoothstep(0.16, 0.61, edge));
}
