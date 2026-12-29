// Matches LightUpload in PointLightGrid.cpp. A zero word count selects direct evaluation.
const uint TILE_SIZE = 16u;
const uint DEPTH_SLICES = 32u;
const float SLICES_PER_OCTAVE = 4.0;

struct PointLight
{
    vec4 positionRange;
    vec4 colorIntensity;
    vec4 falloff;
};

layout(set = 0, binding = 1, std430)
#ifndef BUILD_POINT_LIGHT_GRID
readonly
#endif
buffer PointLights
{
    uvec4 viewport;
    uint count;
    uint words;
    uint columns;
    uint rows;
    PointLight lights[128];
    uint masks[];
} points;
